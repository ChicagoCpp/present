#include "present/media/AudioDsp.h"

#include <QtEndian>

#include <algorithm>
#include <cmath>

namespace present::media
{
	namespace
	{
		float readSample(QAudioFormat::SampleFormat format, uchar const* p)
		{
			switch (format)
			{
			case QAudioFormat::UInt8:
				return (int(*p) - 128) / 128.0f;
			case QAudioFormat::Int16:
				return qFromUnaligned<qint16>(p) / 32768.0f;
			case QAudioFormat::Int32:
				return float(qFromUnaligned<qint32>(p) / 2147483648.0);
			case QAudioFormat::Float:
				return qFromUnaligned<float>(p);
			default:
				return 0.0f;
			}
		}

		void writeSample(QAudioFormat::SampleFormat format, float value, uchar* p)
		{
			double const v = std::clamp(double(value), -1.0, 1.0);
			switch (format)
			{
			case QAudioFormat::UInt8:
				*p = uchar(std::lround(v * 127.0) + 128);
				break;
			case QAudioFormat::Int16:
				qToUnaligned(qint16(std::lround(v * 32767.0)), p);
				break;
			case QAudioFormat::Int32:
				qToUnaligned(qint32(std::llround(v * 2147483647.0)), p);
				break;
			case QAudioFormat::Float:
				qToUnaligned(float(v), p);
				break;
			default:
				break;
			}
		}
	} // namespace

	// ------------------------------------------------------------------ StereoConverter

	StereoConverter::StereoConverter(int outputRate)
		: m_outputRate(outputRate)
	{
	}

	void StereoConverter::convert(
		QAudioFormat const& format, void const* data, qsizetype frameCount, std::vector<float>& out)
	{
		int const channels = format.channelCount();
		int const bytesPerSample = format.bytesPerSample();
		if (frameCount <= 0 || channels <= 0 || bytesPerSample <= 0 || !data)
		{
			return;
		}
		QAudioFormat::SampleFormat const sampleFormat = format.sampleFormat();
		int const right = channels > 1 ? 1 : 0;
		// Surround sources keep their dialogue: fold the centre channel into both sides.
		int const center = channels > 2 ? format.channelOffset(QAudioFormat::FrontCenter) : -1;

		m_scratch.resize(size_t(frameCount) * 2);
		auto const* frame = static_cast<uchar const*>(data);
		for (qsizetype i = 0; i < frameCount; ++i, frame += format.bytesPerFrame())
		{
			float left = readSample(sampleFormat, frame);
			float rightValue = readSample(sampleFormat, frame + right * bytesPerSample);
			if (center >= 0)
			{
				float const c = 0.7071f * readSample(sampleFormat, frame + center * bytesPerSample);
				left += c;
				rightValue += c;
			}
			m_scratch[size_t(i) * 2] = left;
			m_scratch[size_t(i) * 2 + 1] = rightValue;
		}
		convertStereo(format.sampleRate(), m_scratch.data(), frameCount, out);
	}

	void StereoConverter::convertStereo(
		int inputRate, float const* stereo, qsizetype frameCount, std::vector<float>& out)
	{
		if (frameCount <= 0 || inputRate <= 0 || m_outputRate <= 0)
		{
			return;
		}
		m_inputRate = inputRate;
		double const step = double(inputRate) / m_outputRate;

		// Input frame k: k == 0 is the previous call's last frame (if any), then `stereo`.
		qsizetype const offset = m_hasPrev ? 1 : 0;
		qsizetype const length = frameCount + offset;
		auto sample = [&](qsizetype k, int channel)
		{ return k < offset ? m_prev[channel] : stereo[(k - offset) * 2 + channel]; };

		double const last = double(length - 1);
		out.reserve(out.size() + size_t((length / step) + 2) * 2);
		while (m_phase <= last)
		{
			auto const i = qsizetype(m_phase);
			auto const fraction = float(m_phase - double(i));
			for (int channel = 0; channel < 2; ++channel)
			{
				float const a = sample(i, channel);
				float const b = i + 1 < length ? sample(i + 1, channel) : a;
				out.push_back(a + fraction * (b - a));
			}
			m_phase += step;
		}
		m_prev[0] = sample(length - 1, 0);
		m_prev[1] = sample(length - 1, 1);
		m_hasPrev = true;
		m_phase -= last; // the last frame becomes frame 0 of the next call
	}

	void StereoConverter::reset()
	{
		m_inputRate = 0;
		m_phase = 0.0;
		m_prev[0] = m_prev[1] = 0.0f;
		m_hasPrev = false;
	}

	// ------------------------------------------------------------------ FrameFifo

	FrameFifo::FrameFifo(qsizetype maxFrames)
		: m_maxFrames(maxFrames)
	{
	}

	void FrameFifo::push(float const* stereo, qsizetype frameCount)
	{
		if (frameCount <= 0)
		{
			return;
		}
		// Reclaim consumed space before growing.
		if (m_readSample > 0 && m_readSample * 2 >= qsizetype(m_samples.size()))
		{
			m_samples.erase(m_samples.begin(), m_samples.begin() + m_readSample);
			m_readSample = 0;
		}
		m_samples.insert(m_samples.end(), stereo, stereo + frameCount * 2);
		qsizetype const excess = frames() - m_maxFrames;
		if (excess > 0)
		{
			m_readSample += excess * 2; // drop the oldest
		}
	}

	void FrameFifo::push(std::vector<float> const& stereo)
	{
		push(stereo.data(), qsizetype(stereo.size() / 2));
	}

	qsizetype FrameFifo::frames() const
	{
		return (qsizetype(m_samples.size()) - m_readSample) / 2;
	}

	qsizetype FrameFifo::mixInto(float* mix, qsizetype frameCount, float gain)
	{
		qsizetype const n = std::min(frames(), frameCount);
		float const* source = m_samples.data() + m_readSample;
		for (qsizetype i = 0; i < n * 2; ++i)
		{
			mix[i] += gain * source[i];
		}
		m_readSample += n * 2;
		if (m_readSample == qsizetype(m_samples.size()))
		{
			m_samples.clear();
			m_readSample = 0;
		}
		return n;
	}

	void FrameFifo::clear()
	{
		m_samples.clear();
		m_readSample = 0;
	}

	// ------------------------------------------------------------------ Voices

	void Voices::add(Clip clip, float gain)
	{
		if (clip && !clip->empty())
		{
			m_voices.push_back(Voice{.clip = std::move(clip), .gain = gain});
		}
	}

	void Voices::mixInto(float* mix, qsizetype frameCount, float gain)
	{
		for (Voice& voice : m_voices)
		{
			auto const total = qsizetype(voice.clip->size());
			qsizetype const n = std::min(frameCount * 2, total - voice.nextSample);
			float const* source = voice.clip->data() + voice.nextSample;
			float const g = gain * voice.gain;
			for (qsizetype i = 0; i < n; ++i)
			{
				mix[i] += g * source[i];
			}
			voice.nextSample += n;
		}
		std::erase_if(m_voices, [](Voice const& voice) { return voice.nextSample >= qsizetype(voice.clip->size()); });
	}

	qsizetype Voices::count() const
	{
		return qsizetype(m_voices.size());
	}

	void Voices::clear()
	{
		m_voices.clear();
	}

	// ------------------------------------------------------------------ helpers

	float peakLevel(float const* samples, qsizetype sampleCount)
	{
		float peak = 0.0f;
		for (qsizetype i = 0; i < sampleCount; ++i)
		{
			peak = std::max(peak, std::abs(samples[i]));
		}
		return peak;
	}

	void fromStereo(
		float const* stereo, qsizetype frameCount, QAudioFormat const& format, QByteArray& out)
	{
		int const channels = format.channelCount();
		int const bytesPerSample = format.bytesPerSample();
		if (frameCount <= 0 || channels <= 0 || bytesPerSample <= 0)
		{
			return;
		}
		qsizetype const start = out.size();
		out.resize(start + frameCount * format.bytesPerFrame(), '\0');
		auto* p = reinterpret_cast<uchar*>(out.data()) + start;
		QAudioFormat::SampleFormat const sampleFormat = format.sampleFormat();
		for (qsizetype i = 0; i < frameCount; ++i)
		{
			float const left = stereo[i * 2];
			float const right = stereo[i * 2 + 1];
			for (int channel = 0; channel < channels; ++channel)
			{
				float value = 0.0f; // extra channels stay silent
				if (channels == 1)
				{
					value = 0.5f * (left + right);
				}
				else if (channel < 2)
				{
					value = channel == 0 ? left : right;
				}
				writeSample(sampleFormat, value, p);
				p += bytesPerSample;
			}
		}
	}
} // namespace present::media
