#include "present/media/VideoPlayer.h"

#include "present/core/SlideNavigator.h"
#include "present/media/AudioDsp.h"

#include <QAudioBufferOutput>
#include <QAudioFormat>
#include <QAudioOutput>
#include <QVideoSink>

namespace present::media
{
	VideoPlayer::VideoPlayer(core::SlideNavigator* navigator, QObject* parent)
		: QObject(parent)
		, m_navigator(navigator)
		, m_monitor(new QAudioOutput(this))
		, m_sink(new QVideoSink(this))
	{
		// Ask for the mix format so the mixer rarely has to convert.
		QAudioFormat tapFormat;
		tapFormat.setSampleRate(kMixSampleRate);
		tapFormat.setChannelCount(kMixChannels);
		tapFormat.setSampleFormat(QAudioFormat::Float);
		m_audioTap = new QAudioBufferOutput(tapFormat, this);

		m_player.setAudioOutput(m_monitor);
		m_player.setAudioBufferOutput(m_audioTap);
		m_player.setVideoSink(m_sink);

		connect(m_sink, &QVideoSink::videoFrameChanged, this, &VideoPlayer::onFrame);
		connect(m_audioTap, &QAudioBufferOutput::audioBufferReceived, this, &VideoPlayer::audioBuffer);
		connect(
			&m_player, &QMediaPlayer::playbackStateChanged, this, &VideoPlayer::stateChanged);
		connect(&m_player, &QMediaPlayer::positionChanged, this, &VideoPlayer::positionChanged);
		connect(&m_player, &QMediaPlayer::durationChanged, this, &VideoPlayer::durationChanged);
		// Some backends learn the length only after reporting the media loaded.
		connect(&m_player, &QMediaPlayer::durationChanged, this, &VideoPlayer::seekToStartIfPending);
		connect(&m_player, &QMediaPlayer::mediaStatusChanged, this, &VideoPlayer::onMediaStatus);
		connect(
			&m_player, &QMediaPlayer::errorOccurred, this,
			[this](QMediaPlayer::Error, QString const& message)
			{ setStatus(tr("Can't play this video: %1").arg(message)); });
		connect(
			m_monitor, &QAudioOutput::volumeChanged, this, &VideoPlayer::monitorVolumeChanged);
		connect(navigator, &core::SlideNavigator::currentChanged, this, &VideoPlayer::rebind);

		rebind();
	}

	VideoPlayer::~VideoPlayer()
	{
		m_player.stop();
	}

	bool VideoPlayer::isPlaying() const
	{
		return m_player.playbackState() == QMediaPlayer::PlayingState;
	}

	qint64 VideoPlayer::position() const
	{
		return m_player.position();
	}

	qint64 VideoPlayer::duration() const
	{
		return m_player.duration();
	}

	QString VideoPlayer::status() const
	{
		return m_status;
	}

	float VideoPlayer::monitorVolume() const
	{
		return m_monitor->volume();
	}

	void VideoPlayer::setMonitorVolume(float volume)
	{
		m_monitor->setVolume(volume);
	}

	void VideoPlayer::addVideoSink(QObject* sink)
	{
		auto* videoSink = qobject_cast<QVideoSink*>(sink);
		if (videoSink && !m_viewSinks.contains(videoSink))
		{
			m_viewSinks.append(videoSink);
		}
	}

	void VideoPlayer::play()
	{
		if (m_bound)
		{
			m_player.play();
		}
	}

	void VideoPlayer::pause()
	{
		m_player.pause();
	}

	void VideoPlayer::togglePlayback()
	{
		isPlaying() ? pause() : play();
	}

	void VideoPlayer::seek(qint64 positionMs)
	{
		m_player.setPosition(positionMs);
	}

	void VideoPlayer::rebind()
	{
		std::optional<core::Video> const wanted =
			m_navigator ? m_navigator->currentSlide().video : std::nullopt;
		if (wanted && m_bound && wanted->location == m_bound->location)
		{
			// Same clip (e.g. the title was edited or the video moved): keep playing.
			m_bound = wanted;
			m_player.setLoops(wanted->loop ? QMediaPlayer::Infinite : QMediaPlayer::Once);
			return;
		}

		m_player.stop();
		m_bound = wanted;
		clearViews();
		if (!wanted || wanted->location.isEmpty())
		{
			m_player.setSource({});
			setStatus(wanted ? tr("No video selected") : QString());
			return;
		}
		setStatus(tr("Loading %1…").arg(wanted->location.toDisplayString()));
		// Seeking needs the length (to clamp to it), which is known once loaded.
		m_seekToStartPending = wanted->startSeconds != 0.0;
		m_player.setLoops(wanted->loop ? QMediaPlayer::Infinite : QMediaPlayer::Once);
		m_player.setSource(wanted->location);
		if (wanted->autoplay)
		{
			m_player.play();
		}
		else
		{
			// Decode and show the first frame without starting playback.
			m_player.pause();
		}
	}

	void VideoPlayer::onFrame(QVideoFrame const& frame)
	{
		m_viewSinks.removeAll(nullptr);
		for (QVideoSink* sink : std::as_const(m_viewSinks))
		{
			sink->setVideoFrame(frame);
		}
		if (frame.isValid())
		{
			setStatus({});
			emit videoFrame(frame);
		}
	}

	void VideoPlayer::onMediaStatus(QMediaPlayer::MediaStatus status)
	{
		switch (status)
		{
		case QMediaPlayer::InvalidMedia:
			if (m_bound)
			{
				setStatus(tr("Not a playable video: %1").arg(m_bound->location.toDisplayString()));
			}
			break;
		case QMediaPlayer::LoadedMedia:
		case QMediaPlayer::BufferedMedia:
			seekToStartIfPending();
			[[fallthrough]];
		case QMediaPlayer::EndOfMedia:
			// Loaded: drop "Loading…" even if no frame ever arrives (audio-only media).
			setStatus({});
			break;
		default:
			break;
		}
	}

	void VideoPlayer::seekToStartIfPending()
	{
		// The backend ignores seeks while still loading, so wait for both the
		// length and a loaded status, whichever comes last.
		QMediaPlayer::MediaStatus const status = m_player.mediaStatus();
		bool const loaded = status == QMediaPlayer::LoadedMedia ||
							status == QMediaPlayer::BufferingMedia ||
							status == QMediaPlayer::BufferedMedia;
		if (m_seekToStartPending && m_bound && loaded && m_player.duration() > 0)
		{
			m_seekToStartPending = false;
			m_player.setPosition(m_bound->startPositionMs(m_player.duration()));
		}
	}

	void VideoPlayer::setStatus(QString const& status)
	{
		if (status != m_status)
		{
			m_status = status;
			emit stateChanged();
		}
	}

	void VideoPlayer::clearViews()
	{
		m_viewSinks.removeAll(nullptr);
		for (QVideoSink* sink : std::as_const(m_viewSinks))
		{
			sink->setVideoFrame({});
		}
		emit videoFrame({}); // e.g. the virtual camera goes black too
	}
} // namespace present::media
