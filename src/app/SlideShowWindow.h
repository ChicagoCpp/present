#pragma once

#include <QQuickView>

class QScreen;

namespace present::core
{
	class SlideNavigator;
} // namespace present::core

namespace present::capture
{
	class CaptureManager;
} // namespace present::capture

namespace present::media
{
	class VideoPlayer;
} // namespace present::media

namespace present::code
{
	class CodeLoader;
} // namespace present::code

namespace present::app
{
	/// The full-screen presentation output: a separate top-level Qt Quick window
	/// with its own GPU render loop, placed on whichever screen is the projector.
	class SlideShowWindow : public QQuickView
	{
		Q_OBJECT

	public:
		SlideShowWindow(
			core::SlideNavigator* navigator, capture::CaptureManager* capture,
			media::VideoPlayer* player, code::CodeLoader* codeLoader);

		void showOn(QScreen* screen);
	};
} // namespace present::app
