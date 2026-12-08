#include "SlideShowWindow.h"

#include "present/capture/CaptureManager.h"
#include "present/code/CodeLoader.h"
#include "present/code/DownloadCache.h"
#include "present/core/SlideNavigator.h"
#include "present/media/VideoPlayer.h"

#include <QFontDatabase>
#include <QGuiApplication>
#include <QQuickItem>
#include <QScreen>

namespace present::app
{
	SlideShowWindow::SlideShowWindow(
		core::SlideNavigator* navigator, capture::CaptureManager* capture,
		media::VideoPlayer* player, code::CodeLoader* codeLoader, code::DownloadCache* downloads)
	{
		setTitle(QStringLiteral("present: slide show"));
		setResizeMode(QQuickView::SizeRootObjectToView);
		loadFromModule("Present.Ui", "SlideShow");
		if (status() == QQuickView::Error || !rootObject())
		{
			qFatal("Failed to load SlideShow.qml");
		}
		rootObject()->setProperty("navigator", QVariant::fromValue<QObject*>(navigator));
		rootObject()->setProperty("capture", QVariant::fromValue<QObject*>(capture));
		rootObject()->setProperty("player", QVariant::fromValue<QObject*>(player));
		rootObject()->setProperty("codeLoader", QVariant::fromValue<QObject*>(codeLoader));
		rootObject()->setProperty(
			"monospaceFamily", QFontDatabase::systemFont(QFontDatabase::FixedFont).family());
		rootObject()->setProperty("webEngineAvailable", bool(PRESENT_HAS_WEBENGINE));
		rootObject()->setProperty("pdfAvailable", bool(PRESENT_HAS_PDF));
		rootObject()->setProperty("downloads", QVariant::fromValue<QObject*>(downloads));
		// QML emits exitRequested() on Esc; hide the window (it is reused next time).
		connect(rootObject(), SIGNAL(exitRequested()), this, SLOT(close()));
	}

	void SlideShowWindow::showOn(QScreen* screen)
	{
		m_windowed = false;
		setScreen(screen);
		setGeometry(screen->geometry());
		showFullScreen();
		requestActivate();
		rootObject()->forceActiveFocus(); // e.g. from a control clicked last time
	}

	void SlideShowWindow::showInWindow(QRect const& geometry)
	{
		m_windowed = true;
		// Out of full screen first, if it was last shown that way.
		setWindowStates(Qt::WindowNoState);
		if (QScreen* const screen = QGuiApplication::screenAt(geometry.center()))
		{
			setScreen(screen);
		}
		setGeometry(geometry);
		showNormal();
		requestActivate();
		rootObject()->forceActiveFocus();
	}

	QRect SlideShowWindow::windowedGeometry(std::optional<QRect> const& remembered, QScreen* screen)
	{
		// Still on a screen: monitors come and go between talks.
		if (remembered && QGuiApplication::screenAt(remembered->center()))
		{
			return *remembered;
		}
		QRect const available = screen->availableGeometry();
		QSize const size = QSize(1280, 720).boundedTo(available.size() * 9 / 10);
		QRect geometry(QPoint(), size);
		geometry.moveCenter(available.center());
		return geometry;
	}
} // namespace present::app
