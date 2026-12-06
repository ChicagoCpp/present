#include "present/capture/CaptureManager.h"

#include "present/core/Presentation.h"
#include "present/core/SlideNavigator.h"

#include <QCapturableWindow>
#include <QGuiApplication>
#include <QScreen>
#include <QScreenCapture>
#include <QVariantMap>
#include <QVideoSink>
#include <QWindowCapture>

namespace present::capture
{
	namespace
	{
		QScreen* screenNamed(QString const& name)
		{
			for (QScreen* screen : QGuiApplication::screens())
			{
				if (screen->name() == name)
				{
					return screen;
				}
			}
			return nullptr;
		}
	} // namespace

	CaptureManager::CaptureManager(
		core::Presentation* presentation, core::SlideNavigator* navigator, QObject* parent)
		: QObject(parent)
		, m_presentation(presentation)
		, m_navigator(navigator)
		, m_sink(new QVideoSink(this))
	{
		m_session.setVideoSink(m_sink);
		connect(m_sink, &QVideoSink::videoFrameChanged, this, &CaptureManager::onFrame);
		connect(navigator, &core::SlideNavigator::currentChanged, this, &CaptureManager::rebind);

		// Remote viewers get a fresh still once per second (live video is a
		// future extension; see docs/future.md).
		m_snapshotTimer.setInterval(1000);
		connect(&m_snapshotTimer, &QTimer::timeout, this, &CaptureManager::emitSnapshot);

		rebind();
	}

	CaptureManager::~CaptureManager()
	{
		stop();
	}

	bool CaptureManager::isActive() const
	{
		return m_lastFrame.isValid() && (m_screenCapture || m_windowCapture);
	}

	QString CaptureManager::status() const
	{
		return m_status;
	}

	QSize CaptureManager::frameSize() const
	{
		return m_frameSize;
	}

	QRect CaptureManager::cropRect() const
	{
		return m_cropRect;
	}

	QVariantList CaptureManager::screens() const
	{
		QVariantList list;
		for (QScreen* screen : QGuiApplication::screens())
		{
			QSize const size = screen->size();
			QString label = QStringLiteral("%1 (%2×%3)")
								.arg(screen->name())
								.arg(size.width())
								.arg(size.height());
			if (!screen->model().isEmpty())
			{
				label = QStringLiteral("%1 — %2").arg(label, screen->model());
			}
			list.append(QVariantMap{{"name", screen->name()}, {"label", label}});
		}
		return list;
	}

	QVariantList CaptureManager::windows() const
	{
		QVariantList list;
		for (QCapturableWindow const& window : QWindowCapture::capturableWindows())
		{
			QString const title = window.description().trimmed();
			if (!title.isEmpty())
			{
				list.append(QVariantMap{{"title", title}});
			}
		}
		return list;
	}

	void CaptureManager::addVideoSink(QObject* sink)
	{
		auto* videoSink = qobject_cast<QVideoSink*>(sink);
		if (!videoSink || m_viewSinks.contains(videoSink))
		{
			return;
		}
		m_viewSinks.append(videoSink);
		if (m_lastFrame.isValid())
		{
			videoSink->setVideoFrame(m_lastFrame);
		}
	}

	void CaptureManager::addToCurrentSlide()
	{
		if (m_navigator && m_navigator->hasCurrent() && !m_navigator->hasScreenCapture())
		{
			assign(core::ScreenCapture{});
		}
	}

	void CaptureManager::removeFromCurrentSlide()
	{
		if (!m_navigator || !m_navigator->hasCurrent())
		{
			return;
		}
		core::Slide slide = m_navigator->currentSlide();
		slide.screenCapture.reset();
		m_presentation->setSlide(m_navigator->currentIndex(), slide);
	}

	void CaptureManager::useScreen(QString const& screenName)
	{
		assign({.kind = core::ScreenCapture::Kind::Screen, .screenName = screenName});
	}

	void CaptureManager::useWindow(QString const& title)
	{
		assign({.kind = core::ScreenCapture::Kind::Window, .windowTitle = title});
	}

	void CaptureManager::requestRegion(QString const& screenName)
	{
		emit regionSelectionRequested(screenName);
	}

	void CaptureManager::useRegion(QString const& screenName, QRect const& region)
	{
		assign(
			{.kind = core::ScreenCapture::Kind::Region,
			 .screenName = screenName,
			 .region = region});
	}

	void CaptureManager::assign(core::ScreenCapture const& capture)
	{
		if (!m_navigator || !m_presentation || !m_navigator->hasCurrent())
		{
			return;
		}
		core::Slide slide = m_navigator->currentSlide();
		// Picking a new source mustn't move the element: keep its placement.
		core::PageRect const bounds =
			slide.screenCapture ? slide.screenCapture->bounds : capture.bounds;
		slide.screenCapture = capture;
		slide.screenCapture->bounds = bounds;
		// Goes through the model; the navigator's currentChanged then rebinds us.
		m_presentation->setSlide(m_navigator->currentIndex(), slide);
	}

	void CaptureManager::rebind()
	{
		std::optional<core::ScreenCapture> const wanted =
			m_navigator ? m_navigator->currentSlide().screenCapture : std::nullopt;
		if (wanted.has_value() == m_bound.has_value()
			&& (!wanted || core::sameSource(*wanted, *m_bound)))
		{
			// e.g. the title was edited or the element moved: keep the running capture
			m_bound = wanted;
			return;
		}
		stop();
		m_bound = wanted;
		if (wanted && wanted->kind != core::ScreenCapture::Kind::Unset)
		{
			start(*wanted);
		}
		else
		{
			setStatus(wanted ? core::describe(*wanted) : QString());
			emit snapshot({}); // remote viewers: nothing to show
		}
	}

	void CaptureManager::start(core::ScreenCapture const& capture)
	{
		using Kind = core::ScreenCapture::Kind;
		if (capture.kind == Kind::Window)
		{
			QList<QCapturableWindow> const windows = QWindowCapture::capturableWindows();
			QStringList titles;
			for (QCapturableWindow const& w : windows)
			{
				titles << w.description();
			}
			qsizetype const index = core::findWindowByTitle(titles, capture.windowTitle);
			if (index < 0)
			{
				setStatus(tr("Window not found: %1").arg(capture.windowTitle));
				return;
			}
			m_windowCapture = new QWindowCapture(this);
			m_windowCapture->setWindow(windows[index]);
			connect(
				m_windowCapture, &QWindowCapture::errorOccurred, this,
				[this](QWindowCapture::Error, QString const& message) { setStatus(message); });
			m_session.setWindowCapture(m_windowCapture);
			m_windowCapture->start();
		}
		else
		{
			m_screen = screenNamed(capture.screenName);
			if (!m_screen)
			{
				setStatus(tr("Screen not found: %1").arg(capture.screenName));
				return;
			}
			startScreenCapture(m_screen);
		}
		setStatus(tr("Starting capture…"));
		m_snapshotPending = true; // first frame goes to remote viewers right away
		m_snapshotTimer.start();
	}

	void CaptureManager::startScreenCapture(QScreen* source)
	{
		m_screenCapture = new QScreenCapture(this);
		m_screenCapture->setScreen(source);
		connect(
			m_screenCapture, &QScreenCapture::errorOccurred, this,
			[this](QScreenCapture::Error, QString const& message)
			{ onScreenCaptureError(message); });
		m_session.setScreenCapture(m_screenCapture);
		m_screenCapture->start();
	}

	void CaptureManager::onScreenCaptureError(QString const& message)
	{
		QScreen* const primary = QGuiApplication::primaryScreen();
		bool const capturingPrimary = m_screenCapture && m_screenCapture->screen() == primary;
		if (m_lastFrame.isValid() || capturingPrimary || !m_screen)
		{
			setStatus(message);
			return;
		}
		// Some backends can't capture a non-primary monitor on its own (Qt's X11
		// backend with one X screen spanning several monitors fails with "Cannot
		// get window attributes"). Its primary-screen capture delivers the whole
		// desktop instead, and onFrame() crops the wanted monitor out of it.
		// Restart from the event loop: we're inside the failing object's signal.
		QMetaObject::invokeMethod(
			this,
			[this, primary]
			{
				if (!m_screenCapture || !m_screen)
				{
					return;
				}
				m_session.setScreenCapture(nullptr);
				m_screenCapture->deleteLater();
				m_screenCapture = nullptr;
				startScreenCapture(primary);
			},
			Qt::QueuedConnection);
	}

	void CaptureManager::stop()
	{
		m_snapshotTimer.stop();
		m_snapshotPending = false;
		m_session.setScreenCapture(nullptr);
		m_session.setWindowCapture(nullptr);
		delete m_screenCapture;
		m_screenCapture = nullptr;
		delete m_windowCapture;
		m_windowCapture = nullptr;
		m_screen = nullptr;
		m_lastFrame = {};
		for (QVideoSink* sink : std::as_const(m_viewSinks))
		{
			if (sink)
			{
				sink->setVideoFrame({});
			}
		}
		if (m_frameSize.isValid() || !m_cropRect.isNull())
		{
			m_frameSize = {};
			m_cropRect = {};
			emit frameGeometryChanged();
		}
		emit stateChanged();
	}

	void CaptureManager::setStatus(QString const& status)
	{
		if (status != m_status)
		{
			m_status = status;
			emit stateChanged();
		}
	}

	void CaptureManager::onFrame(QVideoFrame const& frame)
	{
		if (!frame.isValid() || (!m_screenCapture && !m_windowCapture))
		{
			return;
		}
		bool const wasActive = isActive();
		m_lastFrame = frame;
		m_viewSinks.removeAll(nullptr);
		for (QVideoSink* sink : std::as_const(m_viewSinks))
		{
			sink->setVideoFrame(frame);
		}

		QRect crop; // null = show the whole frame
		if (m_bound && m_screen && m_bound->kind != core::ScreenCapture::Kind::Window)
		{
			QRect const screenArea = core::screenAreaInFrame(
				m_screen->geometry(), m_screen->virtualGeometry(), m_screen->devicePixelRatio(),
				frame.size());
			if (m_bound->kind == core::ScreenCapture::Kind::Region)
			{
				crop = core::regionInFrame(m_bound->region, m_screen->size(), screenArea);
			}
			else if (screenArea.size() != frame.size())
			{
				crop = screenArea;
			}
		}
		if (frame.size() != m_frameSize || crop != m_cropRect)
		{
			m_frameSize = frame.size();
			m_cropRect = crop;
			emit frameGeometryChanged();
		}
		if (!wasActive)
		{
			m_status.clear();
			emit stateChanged();
		}
		if (m_snapshotPending)
		{
			m_snapshotPending = false;
			emitSnapshot();
		}
	}

	void CaptureManager::emitSnapshot()
	{
		if (!m_lastFrame.isValid())
		{
			return;
		}
		QImage image = m_lastFrame.toImage();
		if (!m_cropRect.isNull())
		{
			image = image.copy(m_cropRect);
		}
		emit snapshot(image);
	}
} // namespace present::capture
