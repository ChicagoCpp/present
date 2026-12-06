#pragma once

#include "present/core/Slide.h"

#include <QList>
#include <QMediaPlayer>
#include <QObject>
#include <QPointer>
#include <QVideoFrame>

#include <optional>

class QAudioBuffer;
class QAudioBufferOutput;
class QAudioOutput;
class QVideoSink;

namespace present::core
{
	class SlideNavigator;
} // namespace present::core

namespace present::media
{
	/// Plays the current slide's Video element.
	///
	/// Like CaptureManager, there is one player shared by every view of the
	/// current slide (editor canvas, full-screen show): its frames are fanned out
	/// to each registered QVideoSink. Its audio goes two ways: to a local output
	/// so the presenter hears it, and, as decoded buffers (audioBuffer()), to the
	/// AudioMixer for the virtual microphone. Frames are also re-emitted
	/// (videoFrame()) for outputs such as a virtual camera.
	class VideoPlayer : public QObject
	{
		Q_OBJECT
		Q_PROPERTY(bool playing READ isPlaying NOTIFY stateChanged)
		Q_PROPERTY(qint64 position READ position NOTIFY positionChanged)
		Q_PROPERTY(qint64 duration READ duration NOTIFY durationChanged)
		/// Loading/error text to show instead of a picture; empty once it plays.
		Q_PROPERTY(QString status READ status NOTIFY stateChanged)
		/// Volume the presenter hears locally (0..1); the mixer's level is separate.
		Q_PROPERTY(float monitorVolume READ monitorVolume WRITE setMonitorVolume NOTIFY
					   monitorVolumeChanged)

	public:
		explicit VideoPlayer(core::SlideNavigator* navigator, QObject* parent = nullptr);
		~VideoPlayer() override;

		bool isPlaying() const;
		qint64 position() const;
		qint64 duration() const;
		QString status() const;
		float monitorVolume() const;
		void setMonitorVolume(float volume);

		/// Register a QML VideoOutput's videoSink to receive frames.
		Q_INVOKABLE void addVideoSink(QObject* sink);

	public slots:
		void play();
		void pause();
		void togglePlayback();
		void seek(qint64 positionMs);

	signals:
		void stateChanged();
		void positionChanged();
		void durationChanged();
		void monitorVolumeChanged();
		/// Decoded audio as it plays (48 kHz stereo float where the backend allows).
		void audioBuffer(QAudioBuffer const& buffer);
		/// Each decoded video frame as it is shown; an invalid frame when the
		/// picture is cleared (another video, or none, is loaded).
		void videoFrame(QVideoFrame const& frame);

	private:
		void rebind();
		void onFrame(QVideoFrame const& frame);
		void onMediaStatus(QMediaPlayer::MediaStatus status);
		void seekToStartIfPending();
		void setStatus(QString const& status);
		void clearViews();

		QPointer<core::SlideNavigator> m_navigator;
		QMediaPlayer m_player;
		QAudioOutput* m_monitor = nullptr;
		QAudioBufferOutput* m_audioTap = nullptr;
		QVideoSink* m_sink = nullptr; ///< the player's own sink; fans out from here
		QList<QPointer<QVideoSink>> m_viewSinks;
		std::optional<core::Video> m_bound; ///< the video currently loaded
		bool m_seekToStartPending = false;  ///< seek to m_bound's start once its length is known
		QString m_status;
	};
} // namespace present::media
