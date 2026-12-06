#include "SlideShowWindow.h"

#include "present/capture/CaptureManager.h"
#include "present/core/SlideNavigator.h"
#include "present/media/VideoPlayer.h"

#include <QQuickItem>
#include <QScreen>

namespace present::app
{
	SlideShowWindow::SlideShowWindow(
		core::SlideNavigator* navigator, capture::CaptureManager* capture,
		media::VideoPlayer* player)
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
		// QML emits exitRequested() on Esc; hide the window (it is reused next time).
		connect(rootObject(), SIGNAL(exitRequested()), this, SLOT(close()));
	}

	void SlideShowWindow::showOn(QScreen* screen)
	{
		setScreen(screen);
		setGeometry(screen->geometry());
		showFullScreen();
		requestActivate();
	}
} // namespace present::app
