// Slide times: when each slide was first shown, as CSV rows with YouTube
// chapter timestamps.
#include "present/core/SlideTimes.h"

#include <gtest/gtest.h>

using namespace present::core;

TEST(SlideTimes, TimestampsAsYouTubeWritesThem) {
    EXPECT_EQ(youTubeTimestamp(0), QStringLiteral("0:00"));
    EXPECT_EQ(youTubeTimestamp(999), QStringLiteral("0:00")) << "rounded down";
    EXPECT_EQ(youTubeTimestamp(65'000), QStringLiteral("1:05"));
    EXPECT_EQ(youTubeTimestamp(59 * 60'000 + 59'999), QStringLiteral("59:59"));
    EXPECT_EQ(youTubeTimestamp(3'723'000), QStringLiteral("1:02:03"));
    EXPECT_EQ(youTubeTimestamp(-5), QStringLiteral("0:00"));
}

TEST(SlideTimes, CsvFieldsQuotedOnlyWhenNeeded) {
    EXPECT_EQ(csvField(QStringLiteral("Presenter's Present")), QStringLiteral("Presenter's Present"));
    EXPECT_EQ(csvField(QStringLiteral("Capture, video")), QStringLiteral("\"Capture, video\""));
    EXPECT_EQ(csvField(QStringLiteral("The \"present\" app")), QStringLiteral("\"The \"\"present\"\" app\""));
    EXPECT_EQ(csvField(QStringLiteral("two\nlines")), QStringLiteral("\"two\nlines\""));
}

TEST(SlideTimes, OnlyTheFirstVisitToEachSlide) {
    SlideTimes times;
    EXPECT_EQ(SlideTimes::header(), QStringLiteral("time,title\n"));
    EXPECT_EQ(times.firstVisit(0, 0, QStringLiteral("Title")), QStringLiteral("0:00,Title\n"));
    EXPECT_EQ(times.firstVisit(1, 42'500, QStringLiteral("Intro")), QStringLiteral("0:42,Intro\n"));
    EXPECT_FALSE(times.firstVisit(0, 50'000, QStringLiteral("Title")).has_value()) << "back to the start";
    EXPECT_FALSE(times.firstVisit(1, 60'000, QStringLiteral("Intro")).has_value()) << "forward again";
    EXPECT_EQ(times.firstVisit(3, 61'000, QStringLiteral("Skipped ahead")), QStringLiteral("1:01,Skipped ahead\n"));
    EXPECT_EQ(times.firstVisit(2, 70'000, QString()), QStringLiteral("1:10,Slide 3\n")) << "untitled";
    EXPECT_FALSE(times.firstVisit(-1, 0, QStringLiteral("none")).has_value());

    SlideTimes nextShow;
    EXPECT_TRUE(nextShow.firstVisit(0, 0, QStringLiteral("Title")).has_value()) << "each show starts afresh";
}
