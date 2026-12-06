#include "present/media/VirtualCamera.h"

#include "VirtualCameraBackend.h"

#include "present/vcam/SharedFrame.h"

#include <QPainter>

namespace present::media
{
	namespace
	{
		constexpr int kKeepAliveMs = 500;
		/// Frames closer together than this are skipped: the camera runs at
		/// vcam::kFramesPerSecond, so converting more often only costs CPU.
		constexpr qint64 kMinPublishIntervalMs = 1000 / vcam::kFramesPerSecond - 4;
	} // namespace

	VirtualCamera::VirtualCamera(QObject* parent)
		: QObject(parent)
		, m_backend(VirtualCameraBackend::create())
		, m_worker(std::make_unique<QObject>())
	{
		m_keepAlive.setInterval(kKeepAliveMs);
		connect(&m_keepAlive, &QTimer::timeout, this, &VirtualCamera::keepAlive);
		m_throttle.setSingleShot(true);
		connect(&m_throttle, &QTimer::timeout, this, &VirtualCamera::publish);
		m_thread.setObjectName(QStringLiteral("VirtualCamera"));
		m_worker->moveToThread(&m_thread);
	}

	VirtualCamera::~VirtualCamera()
	{
		stop();
		// After this no conversion is running; any result it posted to us is
		// discarded with this object.
		m_thread.quit();
		m_thread.wait();
	}

	bool VirtualCamera::isAvailable()
	{
		return VirtualCameraBackend::create() != nullptr;
	}

	bool VirtualCamera::isRunning() const
	{
		return m_running;
	}

	QImage VirtualCamera::fitToFrame(QImage const& image, QSize size)
	{
		if (image.isNull() || size.isEmpty())
		{
			QImage black(size, QImage::Format_RGB32);
			black.fill(Qt::black);
			return black;
		}
		// QImage::scaled then an unscaled draw: several times faster than
		// letting QPainter scale with SmoothPixmapTransform.
		QImage const scaled = image.size() == size
								  ? image
								  : image.scaled(size, Qt::KeepAspectRatio, Qt::SmoothTransformation);
		if (scaled.size() == size)
		{
			return scaled.convertToFormat(QImage::Format_RGB32);
		}
		QImage frame(size, QImage::Format_RGB32);
		frame.fill(Qt::black);
		QPainter painter(&frame);
		painter.drawImage(
			QPoint((size.width() - scaled.width()) / 2, (size.height() - scaled.height()) / 2),
			scaled);
		return frame;
	}

	bool VirtualCamera::start()
	{
		if (m_running)
		{
			return true;
		}
		if (!m_backend)
		{
			emit error(tr("Virtual cameras aren't supported on this platform yet."));
			return false;
		}
		if (QString const problem = m_backend->start(); !problem.isEmpty())
		{
			emit error(problem);
			return false;
		}
		m_running = true;
		m_attached = false;
		m_thread.start();
		m_keepAlive.start();
		keepAlive();
		emit runningChanged();
		return true;
	}

	void VirtualCamera::stop()
	{
		if (!m_running)
		{
			return;
		}
		m_keepAlive.stop();
		m_throttle.stop();
		m_backend->stop();
		m_running = false;
		m_attached = false;
		emit runningChanged();
	}

	void VirtualCamera::showFrame(QVideoFrame const& frame)
	{
		m_frame = frame;
		if (!m_running || !m_attached)
		{
			return; // converted when an app starts watching
		}
		qint64 const sincePublish =
			m_sincePublish.isValid() ? m_sincePublish.elapsed() : kMinPublishIntervalMs;
		if (frame.isValid() && sincePublish < kMinPublishIntervalMs)
		{
			// Too soon; but if no frame follows (paused), this one must still show.
			if (!m_throttle.isActive())
			{
				m_throttle.start(int(kMinPublishIntervalMs - sincePublish));
			}
			return;
		}
		m_throttle.stop();
		publish();
	}

	void VirtualCamera::keepAlive()
	{
		bool const attached = m_backend->keepAlive();
		if (attached && !m_attached)
		{
			m_attached = true;
			publish(); // an app just started watching: show it the current picture
		}
		m_attached = attached;
	}

	void VirtualCamera::publish()
	{
		// Converting and scaling a frame takes milliseconds (tens in a debug
		// build), so it runs on m_thread. One conversion at a time; frames that
		// arrive meanwhile collapse into one follow-up with the latest frame.
		if (m_converting)
		{
			m_morePending = true;
			return;
		}
		m_converting = true;
		m_morePending = false;
		m_sincePublish.start();
		QMetaObject::invokeMethod(
			m_worker.get(),
			[this, frame = m_frame]
			{
				QImage picture = fitToFrame(
					frame.isValid() ? frame.toImage() : QImage(),
					QSize(vcam::kWidth, vcam::kHeight));
				QMetaObject::invokeMethod(
					this, [this, picture = std::move(picture)] { converted(picture); },
					Qt::QueuedConnection);
			},
			Qt::QueuedConnection);
	}

	void VirtualCamera::converted(QImage const& picture)
	{
		m_converting = false;
		if (m_running && m_attached)
		{
			m_backend->write(picture);
		}
		if (m_morePending)
		{
			publish();
		}
	}
} // namespace present::media
