#pragma once

#include "present/media/AudioDsp.h"

#include <QAudioDevice>
#include <QAudioFormat>
#include <QByteArray>
#include <QObject>
#include <QTimer>

#include <vector>

class QAudioBuffer;
class QAudioSink;
class QAudioSource;
class QIODevice;

namespace present::media
{
	/// Mixes the presenter's microphone with the playing video's audio (and
	/// any sound effects) and plays the result into an output device: the
	/// input side of a virtual microphone. With no microphone and the
	/// speakers as output, it's also how sound effects play locally.
	///
	/// A video-conferencing app can't use another app's *output* as a mic
	/// directly, so the output device is the "speaker" end of a virtual cable
	/// whose "microphone" end the conferencing app uses:
	///   * Windows: VB-Audio Virtual Cable (output "CABLE Input", mic "CABLE Output").
	///   * Linux: a PipeWire/PulseAudio null sink; its monitor is the mic.
	///   * macOS: BlackHole or a similar loopback driver.
	///
	/// Both inputs are converted to the mix format (AudioDsp.h) and buffered in
	/// FIFOs that cap their delay; a timer pulls from them every 10 ms. A source
	/// with nothing to give (video paused, no mic chosen) contributes silence.
	class AudioMixer : public QObject
	{
		Q_OBJECT
		Q_PROPERTY(bool running READ isRunning NOTIFY runningChanged)

	public:
		explicit AudioMixer(QObject* parent = nullptr);
		~AudioMixer() override;

		/// Microphone to mix in; a null device means none (video audio only).
		void setInputDevice(QAudioDevice const& device);
		QAudioDevice inputDevice() const;
		/// Where the mix goes, normally a virtual cable's playback end.
		void setOutputDevice(QAudioDevice const& device);
		QAudioDevice outputDevice() const;

		/// Linear gains, 0 = muted, 1 = unchanged (up to 2 allowed).
		void setMicGain(float gain);
		float micGain() const;
		void setMediaGain(float gain);
		float mediaGain() const;

		bool isRunning() const;
		/// Opens the devices and starts mixing; on failure returns false and emits error().
		bool start();
		void stop();

		/// Peak levels (0..1) since the last levelsChanged(), for meters.
		float micLevel() const;
		float mediaLevel() const;
		float outputLevel() const;

	public slots:
		/// Feed decoded video audio (connect VideoPlayer::audioBuffer here).
		void addMediaAudio(QAudioBuffer const& buffer);
		/// Plays a sound effect into the mix, over whatever else is playing
		/// (SoundEffects calls this), at `gain` times the media level. Does
		/// nothing unless running.
		void playClip(present::media::Clip const& clip, float gain);

	signals:
		void runningChanged();
		/// About 20 times a second while running.
		void levelsChanged();
		void error(QString const& message);

	private:
		void readMicrophone();
		void pump();
		void fail(QString const& message);
		bool restartIfRunning();

		QAudioDevice m_inputDevice;
		QAudioDevice m_outputDevice;
		float m_micGain = 1.0f;
		float m_mediaGain = 1.0f;

		QAudioSource* m_source = nullptr;
		QIODevice* m_sourceIo = nullptr;
		QAudioFormat m_sourceFormat;
		QAudioSink* m_sink = nullptr;
		QIODevice* m_sinkIo = nullptr;
		QAudioFormat m_sinkFormat;

		StereoConverter m_micConverter;
		StereoConverter m_mediaConverter;
		StereoConverter m_outputConverter;
		FrameFifo m_mic;
		FrameFifo m_media;
		Voices m_effects; ///< sound effects playing
		QByteArray m_pending; ///< converted output the device couldn't take yet
		std::vector<float> m_scratch;
		std::vector<float> m_mix;
		std::vector<float> m_resampled;
		QTimer m_pumpTimer;
		int m_pumpsSinceLevels = 0;

		float m_micPeak = 0.0f;
		float m_mediaPeak = 0.0f;
		float m_outputPeak = 0.0f;
		float m_micLevel = 0.0f;
		float m_mediaLevel = 0.0f;
		float m_outputLevel = 0.0f;
	};
} // namespace present::media
