#include "present/media/AudioMixer.h"

#include <QAudioBuffer>
#include <QAudioSink>
#include <QAudioSource>
#include <QIODevice>

#include <algorithm>

namespace present::media
{
	namespace
	{
		constexpr int kPumpIntervalMs = 10;
		constexpr qint64 kSinkBufferUs = 60'000;   // output latency we accept
		constexpr qint64 kSourceBufferUs = 20'000; // microphone read granularity
		constexpr qsizetype kMicMaxFrames = kMixSampleRate * 150 / 1000;
		constexpr qsizetype kMediaMaxFrames = kMixSampleRate; // decoders can run ahead

		/// The device's preferred format, or the mix format when it supports that.
		QAudioFormat formatFor(QAudioDevice const& device)
		{
			QAudioFormat mix;
			mix.setSampleRate(kMixSampleRate);
			mix.setChannelCount(kMixChannels);
			mix.setSampleFormat(QAudioFormat::Float);
			return device.isFormatSupported(mix) ? mix : device.preferredFormat();
		}
	} // namespace

	AudioMixer::AudioMixer(QObject* parent)
		: QObject(parent)
		, m_mic(kMicMaxFrames)
		, m_media(kMediaMaxFrames)
	{
		m_pumpTimer.setInterval(kPumpIntervalMs);
		m_pumpTimer.setTimerType(Qt::PreciseTimer);
		connect(&m_pumpTimer, &QTimer::timeout, this, &AudioMixer::pump);
	}

	AudioMixer::~AudioMixer()
	{
		stop();
	}

	void AudioMixer::setInputDevice(QAudioDevice const& device)
	{
		if (device != m_inputDevice)
		{
			m_inputDevice = device;
			restartIfRunning();
		}
	}

	QAudioDevice AudioMixer::inputDevice() const
	{
		return m_inputDevice;
	}

	void AudioMixer::setOutputDevice(QAudioDevice const& device)
	{
		if (device != m_outputDevice)
		{
			m_outputDevice = device;
			restartIfRunning();
		}
	}

	QAudioDevice AudioMixer::outputDevice() const
	{
		return m_outputDevice;
	}

	void AudioMixer::setMicGain(float gain)
	{
		m_micGain = std::clamp(gain, 0.0f, 2.0f);
	}

	float AudioMixer::micGain() const
	{
		return m_micGain;
	}

	void AudioMixer::setMediaGain(float gain)
	{
		m_mediaGain = std::clamp(gain, 0.0f, 2.0f);
	}

	float AudioMixer::mediaGain() const
	{
		return m_mediaGain;
	}

	bool AudioMixer::isRunning() const
	{
		return m_sink != nullptr;
	}

	bool AudioMixer::start()
	{
		stop();
		if (m_outputDevice.isNull())
		{
			fail(tr("Choose an output device for the mix."));
			return false;
		}

		m_sinkFormat = formatFor(m_outputDevice);
		m_sink = new QAudioSink(m_outputDevice, m_sinkFormat, this);
		m_sink->setBufferSize(m_sinkFormat.bytesForDuration(kSinkBufferUs));
		m_sinkIo = m_sink->start();
		if (!m_sinkIo)
		{
			fail(tr("Can't open %1 for output.").arg(m_outputDevice.description()));
			return false;
		}
		m_outputConverter = StereoConverter(m_sinkFormat.sampleRate());

		if (!m_inputDevice.isNull())
		{
			m_sourceFormat = formatFor(m_inputDevice);
			m_source = new QAudioSource(m_inputDevice, m_sourceFormat, this);
			m_source->setBufferSize(m_sourceFormat.bytesForDuration(kSourceBufferUs));
			m_sourceIo = m_source->start();
			if (!m_sourceIo)
			{
				fail(tr("Can't open microphone %1.").arg(m_inputDevice.description()));
				return false;
			}
			connect(m_sourceIo, &QIODevice::readyRead, this, &AudioMixer::readMicrophone);
		}

		m_pumpTimer.start();
		emit runningChanged();
		return true;
	}

	void AudioMixer::stop()
	{
		bool const wasRunning = isRunning();
		m_pumpTimer.stop();
		if (m_source)
		{
			m_source->stop();
			delete m_source;
			m_source = nullptr;
			m_sourceIo = nullptr;
		}
		if (m_sink)
		{
			m_sink->stop();
			delete m_sink;
			m_sink = nullptr;
			m_sinkIo = nullptr;
		}
		m_mic.clear();
		m_media.clear();
		m_effects.clear();
		m_pending.clear();
		m_micConverter.reset();
		m_mediaConverter.reset();
		m_micLevel = m_mediaLevel = m_outputLevel = 0.0f;
		m_micPeak = m_mediaPeak = m_outputPeak = 0.0f;
		if (wasRunning)
		{
			emit levelsChanged();
			emit runningChanged();
		}
	}

	float AudioMixer::micLevel() const
	{
		return m_micLevel;
	}

	float AudioMixer::mediaLevel() const
	{
		return m_mediaLevel;
	}

	float AudioMixer::outputLevel() const
	{
		return m_outputLevel;
	}

	void AudioMixer::addMediaAudio(QAudioBuffer const& buffer)
	{
		if (!isRunning() || !buffer.isValid())
		{
			return;
		}
		m_scratch.clear();
		m_mediaConverter.convert(
			buffer.format(), buffer.constData<char>(), buffer.frameCount(), m_scratch);
		m_mediaPeak =
			std::max(m_mediaPeak, m_mediaGain * peakLevel(m_scratch.data(), qsizetype(m_scratch.size())));
		m_media.push(m_scratch);
	}

	void AudioMixer::playClip(Clip const& clip, float gain)
	{
		if (isRunning())
		{
			m_effects.add(clip, gain);
		}
	}

	void AudioMixer::readMicrophone()
	{
		if (!m_sourceIo)
		{
			return;
		}
		QByteArray const data = m_sourceIo->readAll();
		int const bytesPerFrame = m_sourceFormat.bytesPerFrame();
		if (bytesPerFrame <= 0 || data.isEmpty())
		{
			return;
		}
		m_scratch.clear();
		m_micConverter.convert(m_sourceFormat, data.constData(), data.size() / bytesPerFrame, m_scratch);
		m_micPeak =
			std::max(m_micPeak, m_micGain * peakLevel(m_scratch.data(), qsizetype(m_scratch.size())));
		m_mic.push(m_scratch);
	}

	void AudioMixer::pump()
	{
		if (!m_sink || !m_sinkIo)
		{
			return;
		}
		if (m_sink->error() != QtAudio::NoError)
		{
			fail(tr("Lost the output device %1.").arg(m_outputDevice.description()));
			return;
		}

		// Finish what the device couldn't take last time before mixing more.
		if (!m_pending.isEmpty())
		{
			qint64 const written = m_sinkIo->write(m_pending);
			m_pending.remove(0, std::max<qint64>(0, written));
		}
		int const bytesPerFrame = m_sinkFormat.bytesPerFrame();
		qsizetype const freeFrames = bytesPerFrame > 0 ? m_sink->bytesFree() / bytesPerFrame : 0;
		qsizetype const minFrames = m_sinkFormat.sampleRate() / 200; // 5 ms
		if (m_pending.isEmpty() && freeFrames >= minFrames)
		{
			// Mix at the mix rate as many frames as the device has room for.
			auto const frames =
				qsizetype(qint64(freeFrames) * kMixSampleRate / m_sinkFormat.sampleRate());
			m_mix.assign(size_t(frames) * kMixChannels, 0.0f);
			m_mic.mixInto(m_mix.data(), frames, m_micGain);
			m_media.mixInto(m_mix.data(), frames, m_mediaGain);
			m_effects.mixInto(m_mix.data(), frames, m_mediaGain);
			m_outputPeak = std::max(m_outputPeak, peakLevel(m_mix.data(), qsizetype(m_mix.size())));

			QByteArray bytes;
			if (m_sinkFormat.sampleRate() == kMixSampleRate)
			{
				fromStereo(m_mix.data(), frames, m_sinkFormat, bytes);
			}
			else
			{
				m_resampled.clear();
				m_outputConverter.convertStereo(kMixSampleRate, m_mix.data(), frames, m_resampled);
				fromStereo(
					m_resampled.data(), qsizetype(m_resampled.size() / 2), m_sinkFormat, bytes);
			}
			qint64 const written = m_sinkIo->write(bytes);
			m_pending = bytes.mid(std::max<qint64>(0, written));
		}

		if (++m_pumpsSinceLevels >= 50 / kPumpIntervalMs)
		{
			m_pumpsSinceLevels = 0;
			m_micLevel = std::min(m_micPeak, 1.0f);
			m_mediaLevel = std::min(m_mediaPeak, 1.0f);
			m_outputLevel = std::min(m_outputPeak, 1.0f);
			m_micPeak = m_mediaPeak = m_outputPeak = 0.0f;
			emit levelsChanged();
		}
	}

	void AudioMixer::fail(QString const& message)
	{
		stop();
		emit error(message);
	}

	bool AudioMixer::restartIfRunning()
	{
		return isRunning() ? start() : true;
	}
} // namespace present::media
