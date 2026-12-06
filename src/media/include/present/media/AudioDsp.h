#pragma once

#include <QAudioFormat>
#include <QByteArray>

#include <memory>
#include <vector>

/// Small, device-free building blocks for mixing audio: format conversion,
/// resampling and buffering. Everything is mixed as interleaved stereo float
/// samples in [-1, 1] at kMixSampleRate ("the mix format").
namespace present::media
{
	inline constexpr int kMixSampleRate = 48000;
	inline constexpr int kMixChannels = 2;

	/// Converts audio in any QAudioFormat to stereo float at `outputRate`.
	///
	/// Keeps state between calls (linear interpolation across the boundary), so
	/// a stream fed in arbitrary pieces resamples without clicks. Use one
	/// converter per stream.
	class StereoConverter
	{
	public:
		explicit StereoConverter(int outputRate = kMixSampleRate);

		/// Appends `frameCount` frames of `data` (laid out as `format`) to `out`,
		/// converted to stereo float at the output rate.
		void convert(
			QAudioFormat const& format, void const* data, qsizetype frameCount,
			std::vector<float>& out);
		/// Same, for audio already in stereo float (e.g. the mix itself).
		void convertStereo(
			int inputRate, float const* stereo, qsizetype frameCount, std::vector<float>& out);
		/// Forget the stream so far (e.g. when the source changes).
		void reset();

	private:
		int m_outputRate;
		int m_inputRate = 0;
		double m_phase = 0.0; ///< next output frame's position in input frames, 0 = m_prev
		float m_prev[2]{};	  ///< last input frame of the previous call
		bool m_hasPrev = false;
		std::vector<float> m_scratch;
	};

	/// A FIFO of stereo float frames between a producer (microphone, video) and
	/// the mixer. If the producer gets ahead (bursts, or its clock running a
	/// little fast), the oldest audio beyond `maxFrames` is dropped, which bounds
	/// the delay it can add.
	class FrameFifo
	{
	public:
		explicit FrameFifo(qsizetype maxFrames);

		void push(float const* stereo, qsizetype frameCount);
		void push(std::vector<float> const& stereo);
		qsizetype frames() const;
		/// Adds up to `frameCount` of the oldest frames, times `gain`, into `mix`
		/// and removes them. Returns how many frames there were to add.
		qsizetype mixInto(float* mix, qsizetype frameCount, float gain);
		void clear();

	private:
		qsizetype m_maxFrames;
		std::vector<float> m_samples;
		qsizetype m_readSample = 0; ///< index of the oldest unread sample
	};

	/// A decoded sound, whole: stereo float frames at kMixSampleRate. Shared,
	/// so the same sound can play many times at once without copies.
	using Clip = std::shared_ptr<std::vector<float> const>;

	/// Sounds playing at once (sound effects), each from its start to its end,
	/// summed. Unlike a FrameFifo, a sound added while another plays plays
	/// over it, not after it.
	class Voices
	{
	public:
		/// Starts `clip` at the next mixInto(), at `gain` (1 = as recorded).
		void add(Clip clip, float gain);
		/// Adds the next `frameCount` frames of every sound playing into `mix`
		/// (stereo), times `gain`; sounds that end are forgotten.
		void mixInto(float* mix, qsizetype frameCount, float gain);
		/// How many sounds are playing.
		qsizetype count() const;
		void clear();

	private:
		struct Voice
		{
			Clip clip;
			qsizetype nextSample = 0;
			float gain = 1.0f;
		};
		std::vector<Voice> m_voices;
	};

	/// Largest absolute sample value, for level meters.
	float peakLevel(float const* samples, qsizetype sampleCount);

	/// Appends stereo float frames to `out` in `format`'s sample format and
	/// channel count (the sample rate is not changed). Samples are clamped to
	/// [-1, 1]; mono gets the average of left and right; extra channels are silent.
	void fromStereo(
		float const* stereo, qsizetype frameCount, QAudioFormat const& format, QByteArray& out);
} // namespace present::media
