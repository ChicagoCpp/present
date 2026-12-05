#pragma once

#include <QRect>
#include <QSize>
#include <QString>
#include <QStringList>

namespace present::core
{
	/// A slide element that mirrors something on the presenter's desktop, live.
	///
	/// This stores a *description* of the source, not an OS handle: window and
	/// screen handles don't survive a restart, so the source is matched again
	/// (by screen name or window title) whenever the slide is shown.
	struct ScreenCapture
	{
		enum class Kind
		{
			Unset,	///< element is on the slide but no source picked yet
			Screen, ///< a whole monitor
			Window, ///< one top-level window
			Region, ///< a rectangle of a monitor
		};

		Kind kind = Kind::Unset;
		QString screenName{};  ///< Screen, Region: QScreen::name()
		QString windowTitle{}; ///< Window: matched against the OS's window titles
		QRect region{};		   ///< Region: in the screen's logical (device-independent) pixels

		friend bool operator==(ScreenCapture const&, ScreenCapture const&) = default;
	};

	/// Human-readable summary, e.g. "Window: Terminal".
	QString describe(ScreenCapture const& capture);

	/// Index of the best match for `wanted` in `titles`: an exact match, else the
	/// first title containing it (case-insensitive), else -1. Window titles drift
	/// (e.g. a browser's active tab), so a looser match keeps old slides working.
	qsizetype findWindowByTitle(QStringList const& titles, QString const& wanted);

	/// Where a monitor lies within a captured frame, in frame pixels.
	///
	/// Capture backends differ. Most deliver just the requested monitor (the
	/// whole frame). Qt's X11 backend (seen in Qt 6.12) instead delivers the
	/// entire virtual desktop when one X screen spans several monitors; then the
	/// monitor is the sub-rectangle at its position in the desktop. We tell the
	/// two apart by comparing the frame size with the monitor's and the
	/// desktop's size in device pixels.
	///
	/// `screenGeometry` and `virtualGeometry` are logical (QScreen::geometry(),
	/// QScreen::virtualGeometry()); `dpr` is QScreen::devicePixelRatio().
	QRect screenAreaInFrame(
		QRect const& screenGeometry, QRect const& virtualGeometry, qreal dpr,
		QSize const& frameSize);

	/// Maps `region` (logical pixels, relative to a screen of `screenSize`) into
	/// frame pixels, given where that screen lies in the frame (`screenArea`,
	/// from screenAreaInFrame). Handles high-DPI scaling; the result is clipped
	/// to `screenArea` and empty if there's no overlap.
	QRect regionInFrame(QRect const& region, QSize const& screenSize, QRect const& screenArea);
} // namespace present::core
