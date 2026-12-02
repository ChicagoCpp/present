#pragma once

#include <QQuickView>

class QScreen;

namespace present::core
{
	class SlideNavigator;
} // namespace present::core

namespace present::app
{
	/// The full-screen presentation output: a separate top-level Qt Quick window
	/// with its own GPU render loop, placed on whichever screen is the projector.
	class SlideShowWindow : public QQuickView
	{
		Q_OBJECT

	public:
		explicit SlideShowWindow(core::SlideNavigator* navigator);

		void showOn(QScreen* screen);
	};
} // namespace present::app
