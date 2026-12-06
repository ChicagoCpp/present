#include "present/media/SoundEffects.h"

#include <QAudioBuffer>
#include <QAudioDecoder>
#include <QDebug>
#include <QMediaDevices>
#include <QTimer>

#include <algorithm>

namespace present::media
{
	namespace
	{
		/// A sound that's ready this much later than asked still plays; any
		/// later and it would no longer go with what it was for.
		constexpr qint64 kLateLimitMs = 300;
	} // namespace

	SoundEffects::SoundEffects(QObject* parent)
		: QObject(parent)
	{
		connect(&m_speakers, &AudioMixer::error, this,
				[](QString const& message) { qWarning().noquote() << "present: sound effects:" << message; });
	}

	SoundEffects::~SoundEffects() = default;

	void SoundEffects::addMixer(AudioMixer* mixer)
	{
		m_mixers.append(mixer);
	}

	void SoundEffects::preload(QUrl const& source)
	{
		if (!source.isEmpty())
		{
			load(source);
		}
	}

	void SoundEffects::play(QUrl const& source, double volume, int delayMs)
	{
		if (source.isEmpty() || volume <= 0.0)
		{
			return;
		}
		Sound& sound = load(source);
		auto const gain = float(volume);
		if (sound.failed)
		{
			return;
		}
		if (!sound.clip)
		{
			Sound::Waiting waiting{.gain = gain, .delayMs = std::max(0, delayMs), .asked = {}};
			waiting.asked.start();
			sound.waiting.push_back(waiting);
			return;
		}
		if (delayMs <= 0)
		{
			start(sound.clip, gain);
		}
		else
		{
			QTimer::singleShot(delayMs, this, [this, clip = sound.clip, gain] { start(clip, gain); });
		}
	}

	SoundEffects::Sound& SoundEffects::load(QUrl const& source)
	{
		QString const key = source.toString();
		auto it = m_sounds.find(key);
		if (it != m_sounds.end())
		{
			return *it->second;
		}
		auto& sound = *m_sounds.emplace(key, std::make_unique<Sound>()).first->second;
		sound.decoder = new QAudioDecoder(this);
		connect(sound.decoder, &QAudioDecoder::bufferReady, this,
				[&sound]
				{
					QAudioBuffer const buffer = sound.decoder->read();
					if (buffer.isValid())
					{
						sound.converter.convert(
							buffer.format(), buffer.constData<char>(), buffer.frameCount(), sound.decoded);
					}
				});
		connect(sound.decoder, &QAudioDecoder::finished, this, [this, &sound] { decoded(sound); });
		connect(sound.decoder, qOverload<QAudioDecoder::Error>(&QAudioDecoder::error), this,
				[this, &sound, key](QAudioDecoder::Error)
				{
					if (sound.failed)
					{
						return;
					}
					sound.failed = true;
					sound.waiting.clear();
					QString const message = tr("Can't play the sound %1: %2").arg(key, sound.decoder->errorString());
					qWarning().noquote() << "present:" << message;
					emit error(message);
					sound.decoder->deleteLater();
					sound.decoder = nullptr;
				});
		sound.decoder->setSource(source);
		sound.decoder->start();
		return sound;
	}

	void SoundEffects::decoded(Sound& sound)
	{
		if (sound.failed)
		{
			return;
		}
		sound.clip = std::make_shared<std::vector<float> const>(std::move(sound.decoded));
		sound.decoded = {};
		if (sound.decoder)
		{
			sound.decoder->deleteLater();
			sound.decoder = nullptr;
		}
		for (Sound::Waiting const& waiting : sound.waiting)
		{
			qint64 const late = waiting.asked.elapsed() - waiting.delayMs;
			if (late <= kLateLimitMs)
			{
				QTimer::singleShot(int(std::max<qint64>(0, -late)), this,
								   [this, clip = sound.clip, gain = waiting.gain] { start(clip, gain); });
			}
		}
		sound.waiting.clear();
	}

	void SoundEffects::start(Clip const& clip, float gain)
	{
		// The speakers: whatever the system's default output is now.
		QAudioDevice const speakers = QMediaDevices::defaultAudioOutput();
		if (!speakers.isNull() && (!m_speakers.isRunning() || m_speakers.outputDevice() != speakers))
		{
			m_speakers.setOutputDevice(speakers);
			m_speakers.start();
		}
		m_speakers.playClip(clip, gain);
		for (QPointer<AudioMixer> const& mixer : m_mixers)
		{
			if (mixer)
			{
				mixer->playClip(clip, gain);
			}
		}
	}
} // namespace present::media
