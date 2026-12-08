#pragma once

#include <QQuickView>
#include <QRect>

#include <optional>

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
	class DownloadCache;
} // namespace present::code

namespace present::app
{
	/// The presentation output: a separate top-level Qt Quick window with its
	/// own GPU render loop. Usually full screen on the projector; or an ordinary
	/// window, for sharing to a video meeting ("share a window") from a single
	/// screen while the editor and its notes stay in front.
	class SlideShowWindow : public QQuickView
	{
		Q_OBJECT

	public:
		SlideShowWindow(
			core::SlideNavigator* navigator, capture::CaptureManager* capture,
			media::VideoPlayer* player, code::CodeLoader* codeLoader, code::DownloadCache* downloads);

		/// Full screen on `screen`.
		void showOn(QScreen* screen);
		/// In an ordinary window at `geometry` (its client area); see
		/// windowedGeometry() for a sensible one.
		void showInWindow(QRect const& geometry);
		/// Whether the show was last shown by showInWindow().
		bool isWindowed() const
		{
			return m_windowed;
		}

		/// Where a windowed show should go: `remembered` if it's still on a
		/// screen, else 1280x720 (16:9, like the page), centred on `screen`.
		static QRect windowedGeometry(std::optional<QRect> const& remembered, QScreen* screen);

	private:
		bool m_windowed = false;
	};
} // namespace present::app
