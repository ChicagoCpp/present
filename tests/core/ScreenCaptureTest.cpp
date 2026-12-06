#include "present/core/ScreenCapture.h"

#include <gtest/gtest.h>

using present::core::describe;
using present::core::findWindowByTitle;
using present::core::regionInFrame;
using present::core::screenAreaInFrame;
using present::core::ScreenCapture;

TEST(ScreenCapture, DescribesEachKind)
{
	EXPECT_EQ(describe(ScreenCapture{}), "No source selected");
	EXPECT_EQ(
		describe({.kind = ScreenCapture::Kind::Screen, .screenName = "HDMI-1"}), "Screen: HDMI-1");
	EXPECT_EQ(
		describe({.kind = ScreenCapture::Kind::Window, .windowTitle = "Terminal"}),
		"Window: Terminal");
	EXPECT_EQ(
		describe(
			{.kind = ScreenCapture::Kind::Region,
			 .screenName = "eDP-1",
			 .region = QRect(10, 20, 300, 200)}),
		"Region of eDP-1 (300×200 at 10,20)");
}

TEST(ScreenCapture, SameSourceIgnoresPlacement)
{
	ScreenCapture const a{.kind = ScreenCapture::Kind::Window, .windowTitle = "Terminal"};
	ScreenCapture moved = a;
	moved.bounds = {.x = 0.0, .y = 0.0, .width = 0.25, .height = 0.25};
	EXPECT_TRUE(present::core::sameSource(a, moved));
	EXPECT_NE(a, moved);

	ScreenCapture other = a;
	other.windowTitle = "Editor";
	EXPECT_FALSE(present::core::sameSource(a, other));
}

TEST(ScreenCapture, FindWindowPrefersExactTitle)
{
	QStringList const titles{"Terminal - build", "Terminal", "Editor"};
	EXPECT_EQ(findWindowByTitle(titles, "Terminal"), 1);
}

TEST(ScreenCapture, FindWindowFallsBackToCaseInsensitiveContains)
{
	// e.g. a browser whose title changed with the active tab since the slide was made
	QStringList const titles{"Editor", "Docs - Mozilla Firefox"};
	EXPECT_EQ(findWindowByTitle(titles, "mozilla firefox"), 1);
	EXPECT_EQ(findWindowByTitle(titles, "Chrome"), -1);
	EXPECT_EQ(findWindowByTitle(titles, ""), -1);
}

// ---- screenAreaInFrame: where a monitor sits within a captured frame ----

TEST(ScreenCapture, ScreenFrameIsTheWholeFrame)
{
	// Windows/macOS style: capturing a monitor yields just that monitor.
	QRect const screen(1920, 0, 1920, 1080);
	QRect const desktop(0, 0, 3840, 2160);
	EXPECT_EQ(screenAreaInFrame(screen, desktop, 1.0, QSize(1920, 1080)), QRect(0, 0, 1920, 1080));
}

TEST(ScreenCapture, DesktopFrameIsCroppedToTheMonitor)
{
	// Qt's X11 backend, 2x2 grid of 1080p monitors: frames are the whole desktop.
	QRect const desktop(0, 0, 3840, 2160);
	QSize const frame(3840, 2160);
	EXPECT_EQ(
		screenAreaInFrame(QRect(1920, 0, 1920, 1080), desktop, 1.0, frame),
		QRect(1920, 0, 1920, 1080));
	EXPECT_EQ(
		screenAreaInFrame(QRect(0, 1080, 1920, 1080), desktop, 1.0, frame),
		QRect(0, 1080, 1920, 1080));
}

TEST(ScreenCapture, HighDpiScreenFrameIsNotMistakenForDesktop)
{
	// A single 2x monitor: 1440x900 logical, 2880x1800 frames, desktop == screen.
	QRect const screen(0, 0, 1440, 900);
	EXPECT_EQ(screenAreaInFrame(screen, screen, 2.0, QSize(2880, 1800)), QRect(0, 0, 2880, 1800));
}

TEST(ScreenCapture, HighDpiDesktopFrameScalesTheOffset)
{
	// Two 2x monitors side by side, desktop frame in device pixels.
	QRect const desktop(0, 0, 2880, 900);
	EXPECT_EQ(
		screenAreaInFrame(QRect(1440, 0, 1440, 900), desktop, 2.0, QSize(5760, 1800)),
		QRect(2880, 0, 2880, 1800));
}

TEST(ScreenCapture, DesktopWithNegativeOriginIsHandled)
{
	// Monitor placed left of the primary: virtual desktop starts at x = -1920.
	QRect const desktop(-1920, 0, 3840, 1080);
	EXPECT_EQ(
		screenAreaInFrame(QRect(-1920, 0, 1920, 1080), desktop, 1.0, QSize(3840, 1080)),
		QRect(0, 0, 1920, 1080));
}

// ---- regionInFrame: a dragged-out region, mapped into frame pixels ----

TEST(ScreenCapture, RegionMapsOneToOneWithoutScaling)
{
	EXPECT_EQ(
		regionInFrame(QRect(100, 50, 400, 300), QSize(1920, 1080), QRect(0, 0, 1920, 1080)),
		QRect(100, 50, 400, 300));
}

TEST(ScreenCapture, RegionScalesToHighDpiFrame)
{
	// A 2x display: logical 1440x900, frames arrive at 2880x1800.
	EXPECT_EQ(
		regionInFrame(QRect(100, 50, 400, 300), QSize(1440, 900), QRect(0, 0, 2880, 1800)),
		QRect(200, 100, 800, 600));
}

TEST(ScreenCapture, RegionIsOffsetToTheMonitorInADesktopFrame)
{
	// Bottom-right monitor of a 2x2 desktop frame.
	EXPECT_EQ(
		regionInFrame(QRect(100, 50, 400, 300), QSize(1920, 1080), QRect(1920, 1080, 1920, 1080)),
		QRect(2020, 1130, 400, 300));
}

TEST(ScreenCapture, RegionIsClippedToItsMonitor)
{
	QRect const area(0, 0, 1920, 1080);
	EXPECT_EQ(
		regionInFrame(QRect(1800, 1000, 400, 300), QSize(1920, 1080), area),
		QRect(1800, 1000, 120, 80));
	EXPECT_TRUE(regionInFrame(QRect(5000, 5000, 10, 10), QSize(1920, 1080), area).isEmpty());
	EXPECT_TRUE(regionInFrame(QRect(0, 0, 10, 10), QSize(1920, 1080), QRect()).isEmpty());
}
