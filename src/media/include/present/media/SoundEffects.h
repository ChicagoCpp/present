#pragma once

#include "present/media/AudioDsp.h"
#include "present/media/AudioMixer.h"

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QUrl>

#include <map>
#include <memory>
#include <vector>

class QAudioDecoder;

namespace present::media
{
	/// Plays short sounds as things happen on a slide: a thunk as a comment
	/// slams down, a whoosh as a slide comes in (core::Transition::sound).
	///
	/// Each sound is decoded once, whole, and kept, so playing it again (or
	/// many times at once) starts at once and overlaps cleanly. It plays on
	/// the default speakers, through a mixer of its own with no microphone,
	/// and into each mixer added with addMixer() (the Audio Mixer, so the
	/// meeting hears it too, at the video level).
	///
	/// One object serves every view: the editor canvas and the show each
	/// call play(), and only the one meant to be heard should (SlideView's
	/// soundsEnabled).
	class SoundEffects : public QObject
	{
		Q_OBJECT

	public:
		explicit SoundEffects(QObject* parent = nullptr);
		~SoundEffects() override;

		/// Also play sounds into `mixer` while it's running.
		void addMixer(AudioMixer* mixer);

		/// Decodes `source` now, so a later play() needn't wait.
		Q_INVOKABLE void preload(QUrl const& source);
		/// Plays `source` after `delayMs`, at `volume` (1 = as recorded). A
		/// sound still decoding plays when it's ready, unless that's too late
		/// to go with what it was for.
		Q_INVOKABLE void play(QUrl const& source, double volume = 1.0, int delayMs = 0);

	signals:
		/// A sound couldn't be read; once per sound.
		void error(QString const& message);

	private:
		struct Sound
		{
			Clip clip; ///< null until decoded
			QAudioDecoder* decoder = nullptr;
			StereoConverter converter;
			std::vector<float> decoded;
			bool failed = false;
			/// Plays asked for before it was decoded.
			struct Waiting
			{
				float gain;
				int delayMs;
				QElapsedTimer asked;
			};
			std::vector<Waiting> waiting;
		};

		Sound& load(QUrl const& source);
		void decoded(Sound& sound);
		void start(Clip const& clip, float gain);

		std::map<QString, std::unique_ptr<Sound>> m_sounds;
		AudioMixer m_speakers;
		QList<QPointer<AudioMixer>> m_mixers;
	};
} // namespace present::media
