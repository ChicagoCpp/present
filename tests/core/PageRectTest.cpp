#include "present/core/PageRect.h"
#include "present/core/ScreenCapture.h"

#include <gtest/gtest.h>

using present::core::PageRect;
using present::core::ScreenCapture;

TEST(PageRect, DefaultsToWholePage)
{
	EXPECT_EQ(PageRect{}.toPixels(QSizeF(1920, 1080)), QRectF(0, 0, 1920, 1080));
}

TEST(PageRect, ScalesFractionsToAnyPageSize)
{
	PageRect const rightHalf{.x = 0.5, .y = 0.0, .width = 0.5, .height = 1.0};
	EXPECT_EQ(rightHalf.toPixels(QSizeF(1920, 1080)), QRectF(960, 0, 960, 1080));
	EXPECT_EQ(rightHalf.toPixels(QSizeF(3840, 2160)), QRectF(1920, 0, 1920, 2160));
}

TEST(PageRect, ToRectFKeepsFractions)
{
	PageRect const r{.x = 0.1, .y = 0.2, .width = 0.3, .height = 0.4};
	EXPECT_EQ(r.toRectF(), QRectF(0.1, 0.2, 0.3, 0.4));
}

TEST(PageRect, CaptureDefaultFitsOnThePage)
{
	PageRect const b = ScreenCapture::kDefaultBounds;
	EXPECT_GE(b.x, 0.0);
	EXPECT_GE(b.y, 0.0);
	EXPECT_LE(b.x + b.width, 1.0);
	EXPECT_LE(b.y + b.height, 1.0);
	// The page is letterboxed to 16:9, so this matches the original 940x630 box at 1920x1080.
	EXPECT_NEAR(b.width * 1920, 940, 1);
	EXPECT_NEAR(b.height * 1080, 630, 1);
}
