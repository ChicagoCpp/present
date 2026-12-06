// Show input recordings: the JSON Lines format, reading it back, and mapping
// positions between windows and the letterboxed page.
#include "present/core/InputRecording.h"

#include <QBuffer>

#include <gtest/gtest.h>

using namespace present::core;
using Type = InputEvent::Type;

namespace {

Recording read(const QByteArray& text) {
    QByteArray data = text;
    QBuffer buffer(&data);
    buffer.open(QIODevice::ReadOnly);
    return readRecording(buffer);
}

} // namespace

TEST(InputRecording, EventTypesHaveNames) {
    EXPECT_EQ(inputEventTypeName(Type::MousePress), "mousePress");
    EXPECT_EQ(inputEventTypeName(Type::KeyRelease), "keyRelease");
    EXPECT_EQ(inputEventType(u"navigated"), Type::Navigated);
    EXPECT_FALSE(inputEventType(u"teleport").has_value());
}

TEST(InputRecording, RoundTripsAHeaderAndEvents) {
    const RecordingHeader header{.appVersion = "0.1.0",
                                 .started = QDateTime(QDate(2026, 12, 6), QTime(19, 30, 5, 250)),
                                 .screenName = "DISPLAY2",
                                 .windowSize = {1920, 1200},
                                 .devicePixelRatio = 1.5,
                                 .slideCount = 7,
                                 .slide = 2,
                                 .step = 1};
    const std::vector<InputEvent> events{
        {.timeMs = 10, .type = Type::MouseMove, .pagePosition = {0.25, 0.5}, .windowPosition = {480, 600}},
        {.timeMs = 20,
         .type = Type::MousePress,
         .pagePosition = {0.25, 0.5},
         .windowPosition = {480, 600},
         .button = 1,
         .buttons = 1,
         .modifiers = 0x04000000},
        {.timeMs = 30, .type = Type::Wheel, .angleDelta = {0, -120}, .pixelDelta = {0, -14}},
        {.timeMs = 40, .type = Type::KeyPress, .key = 0x01000014, .keyName = "Right", .autoRepeat = true},
        {.timeMs = 41, .type = Type::KeyRelease, .key = 0x41, .keyName = "A", .text = "a"},
        {.timeMs = 42, .type = Type::Navigated, .slide = 3, .step = 0},
        {.timeMs = 50, .type = Type::End},
    };
    QByteArray file = toJsonLine(header);
    for (const InputEvent& e : events) {
        file += toJsonLine(e);
    }

    const Recording recording = read(file);
    EXPECT_TRUE(recording.problems.isEmpty()) << recording.problems.join("; ").toStdString();
    ASSERT_TRUE(recording.hasHeader);
    EXPECT_EQ(recording.header, header);
    EXPECT_EQ(recording.events, events);
}

TEST(InputRecording, LinesHoldOnlyWhatTheirTypeUses) {
    const QByteArray key = toJsonLine(InputEvent{.timeMs = 5, .type = Type::KeyPress, .key = 0x4e, .keyName = "N"});
    EXPECT_EQ(key, R"({"key":78,"keyName":"N","mods":0,"t":5,"type":"keyPress"})"
                   "\n");
    const QByteArray nav = toJsonLine(InputEvent{.timeMs = 6, .type = Type::Navigated, .slide = 1, .step = 2});
    EXPECT_EQ(nav, R"({"slide":1,"step":2,"t":6,"type":"navigated"})"
                   "\n");
}

TEST(InputRecording, BadLinesAreReportedAndSkipped) {
    const Recording recording = read(R"({"format":"present-input","version":1,"slide":0,"step":0})"
                                     "\n"
                                     "not json\n"
                                     "\n"
                                     R"({"t":5,"type":"teleport"})"
                                     "\n"
                                     R"({"t":9,"type":"keyPress","key":78})"
                                     "\n"
                                     R"({"t":7,"type":"keyPress","key":32})"
                                     "\n");
    EXPECT_TRUE(recording.hasHeader);
    ASSERT_EQ(recording.problems.size(), 2);
    EXPECT_TRUE(recording.problems[0].startsWith("line 2:"));
    EXPECT_TRUE(recording.problems[1].contains("teleport"));
    ASSERT_EQ(recording.events.size(), 2u);
    EXPECT_EQ(recording.events[0].key, 32) << "events come back in time order";
}

TEST(InputRecording, NoHeaderIsNotARecording) {
    const Recording recording = read(R"({"t":1,"type":"keyPress","key":78})"
                                     "\n");
    EXPECT_FALSE(recording.hasHeader);
    EXPECT_FALSE(recording.problems.isEmpty());
    EXPECT_FALSE(read(R"({"format":"something-else"})").hasHeader);
}

TEST(InputRecording, PageFractionsAllowForLetterboxing) {
    // 16:9 window: the page fills it.
    EXPECT_EQ(toPageFraction({960, 540}, {1920, 1080}), QPointF(0.5, 0.5));
    // 16:10: bars above and below (60 px each).
    EXPECT_EQ(toPageFraction({0, 60}, {1920, 1200}), QPointF(0, 0));
    EXPECT_EQ(toPageFraction({0, 0}, {1920, 1200}).y(), -60.0 / 1080.0) << "in the bar: outside the page";
    // 4:3: bars left and right.
    EXPECT_EQ(toPageFraction({1024, 384}, {1024, 768}), QPointF(1, 0.5));

    // A point on one screen lands on the same spot of the page on another.
    const QPointF page = toPageFraction({300, 700}, {1920, 1200});
    const QPointF there = fromPageFraction(page, {1280, 720});
    EXPECT_NEAR(there.x(), 200.0, 1e-9);
    EXPECT_NEAR(there.y(), (700.0 - 60.0) * 720.0 / 1080.0, 1e-9);
}
