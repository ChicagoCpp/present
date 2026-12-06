#include "present/media/VirtualCamera.h"

#include <gtest/gtest.h>

using present::media::VirtualCamera;

TEST(VirtualCamera, FitToFrameLetterboxesWithoutDistortion)
{
	QImage square(100, 100, QImage::Format_RGB32);
	square.fill(Qt::white);

	QImage const frame = VirtualCamera::fitToFrame(square, QSize(160, 90));
	ASSERT_EQ(frame.size(), QSize(160, 90));
	EXPECT_EQ(frame.format(), QImage::Format_RGB32);
	// 90x90 centred: black bars 35 px wide on each side.
	EXPECT_EQ(frame.pixelColor(10, 45), QColor(Qt::black));
	EXPECT_EQ(frame.pixelColor(150, 45), QColor(Qt::black));
	EXPECT_EQ(frame.pixelColor(80, 45), QColor(Qt::white));
	EXPECT_EQ(frame.pixelColor(80, 0), QColor(Qt::white));
}

TEST(VirtualCamera, FitToFrameOfNothingIsBlack)
{
	QImage const frame = VirtualCamera::fitToFrame(QImage(), QSize(32, 18));
	ASSERT_EQ(frame.size(), QSize(32, 18));
	EXPECT_EQ(frame.pixelColor(16, 9), QColor(Qt::black));
}

TEST(VirtualCamera, StartFailsCleanlyWhereUnavailable)
{
	if (VirtualCamera::isAvailable())
	{
		GTEST_SKIP() << "this platform has a camera; starting it would register a real device";
	}
	VirtualCamera camera;
	QString message;
	QObject::connect(&camera, &VirtualCamera::error, [&](QString const& m) { message = m; });
	EXPECT_FALSE(camera.start());
	EXPECT_FALSE(message.isEmpty());
	EXPECT_FALSE(camera.isRunning());
}
