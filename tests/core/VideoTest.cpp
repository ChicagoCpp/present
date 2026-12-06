#include "present/core/Slide.h"

#include <gtest/gtest.h>

#include <limits>

using present::core::Video;

namespace {

Video startingAt(double seconds) {
    return {.location = QUrl("file:///clip.mp4"), .startSeconds = seconds};
}

} // namespace

TEST(Video, StartsAtTheBeginningByDefault) {
    EXPECT_EQ(Video{}.startSeconds, 0.0);
    EXPECT_EQ(Video{}.startPositionMs(60'000), 0);
}

TEST(Video, StartWithinTheVideoIsUsedAsIs) {
    EXPECT_EQ(startingAt(12.5).startPositionMs(60'000), 12'500);
    EXPECT_EQ(startingAt(0.0004).startPositionMs(60'000), 0) << "rounds to the nearest ms";
}

TEST(Video, StartIsClampedToTheVideosLength) {
    EXPECT_EQ(startingAt(90.0).startPositionMs(60'000), 60'000);
    EXPECT_EQ(startingAt(60.0).startPositionMs(60'000), 60'000);
    EXPECT_EQ(startingAt(1e30).startPositionMs(60'000), 60'000);
    EXPECT_EQ(startingAt(std::numeric_limits<double>::infinity()).startPositionMs(60'000), 60'000);
}

TEST(Video, NegativeOrNaNStartMeansTheBeginning) {
    EXPECT_EQ(startingAt(-5.0).startPositionMs(60'000), 0);
    EXPECT_EQ(startingAt(-std::numeric_limits<double>::infinity()).startPositionMs(60'000), 0);
    EXPECT_EQ(startingAt(std::numeric_limits<double>::quiet_NaN()).startPositionMs(60'000), 0);
}

TEST(Video, UnknownLengthClampsOnlyBelow) {
    EXPECT_EQ(startingAt(12.5).startPositionMs(0), 12'500);
    EXPECT_EQ(startingAt(-1.0).startPositionMs(0), 0);
}
