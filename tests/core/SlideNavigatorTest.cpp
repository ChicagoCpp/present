#include "present/core/SlideNavigator.h"

#include "present/core/Presentation.h"

#include <gtest/gtest.h>

using present::core::Presentation;
using present::core::Slide;
using present::core::SlideNavigator;

namespace {

Slide slide(const char* title) {
    return {.title = QString::fromUtf8(title), .body = {}, .notes = {}};
}

/// Test fixture: a three-slide deck "A", "B", "C" and a navigator over it.
class SlideNavigatorTest : public ::testing::Test {
protected:
    void SetUp() override {
        deck.appendSlide(slide("A"));
        deck.appendSlide(slide("B"));
        deck.appendSlide(slide("C"));
        QObject::connect(&nav, &SlideNavigator::currentChanged, [this] { ++changes; });
    }

    Presentation deck;
    SlideNavigator nav{&deck};
    int changes = 0;
};

} // namespace

TEST(SlideNavigator, EmptyDeckHasNoCurrentSlide) {
    Presentation deck;
    SlideNavigator nav(&deck);
    EXPECT_EQ(nav.currentIndex(), -1);
    EXPECT_FALSE(nav.hasCurrent());
    EXPECT_EQ(nav.title(), "");
    nav.next(); // must not crash or move
    EXPECT_EQ(nav.currentIndex(), -1);
}

TEST(SlideNavigator, FirstSlideAddedBecomesCurrent) {
    Presentation deck;
    SlideNavigator nav(&deck);
    deck.appendSlide(slide("A"));
    EXPECT_EQ(nav.currentIndex(), 0);
    EXPECT_EQ(nav.title(), "A");
}

TEST_F(SlideNavigatorTest, NextAndPreviousStopAtEnds) {
    nav.previous();
    EXPECT_EQ(nav.currentIndex(), 0);
    EXPECT_EQ(changes, 0) << "no signal when nothing moved";

    nav.next();
    nav.next();
    nav.next();
    EXPECT_EQ(nav.currentIndex(), 2);
    EXPECT_EQ(changes, 2);
    EXPECT_EQ(nav.title(), "C");
}

TEST_F(SlideNavigatorTest, FirstAndLast) {
    nav.last();
    EXPECT_EQ(nav.title(), "C");
    nav.first();
    EXPECT_EQ(nav.title(), "A");
}

TEST_F(SlideNavigatorTest, InsertBeforeCurrentKeepsSameSlide) {
    nav.setCurrentIndex(1); // "B"
    deck.insertSlide(0, slide("Intro"));
    EXPECT_EQ(nav.currentIndex(), 2);
    EXPECT_EQ(nav.title(), "B");
}

TEST_F(SlideNavigatorTest, RemovingCurrentShowsReplacementAndNotifies) {
    nav.setCurrentIndex(1); // "B"
    changes = 0;
    deck.removeSlide(1);
    EXPECT_EQ(nav.currentIndex(), 1);
    EXPECT_EQ(nav.title(), "C");
    EXPECT_EQ(changes, 1);
}

TEST_F(SlideNavigatorTest, RemovingLastSlideClampsIndex) {
    nav.last();
    deck.removeSlide(2);
    EXPECT_EQ(nav.currentIndex(), 1);
    EXPECT_EQ(nav.title(), "B");
}

TEST_F(SlideNavigatorTest, RemovingEverythingLeavesNoCurrent) {
    deck.removeSlide(0);
    deck.removeSlide(0);
    deck.removeSlide(0);
    EXPECT_EQ(nav.currentIndex(), -1);
    EXPECT_FALSE(nav.hasCurrent());
}

TEST_F(SlideNavigatorTest, EditingCurrentSlideNotifies) {
    changes = 0;
    deck.setSlide(0, slide("A2"));
    EXPECT_EQ(changes, 1);
    EXPECT_EQ(nav.title(), "A2");

    deck.setSlide(2, slide("C2")); // not the current slide
    EXPECT_EQ(changes, 1);
}

TEST_F(SlideNavigatorTest, ExposesCurrentSlidesScreenCapture)
{
	EXPECT_FALSE(nav.hasScreenCapture());
	EXPECT_EQ(nav.screenCaptureDescription(), "");

	Slide withCapture = deck.slide(0);
	withCapture.screenCapture = present::core::ScreenCapture{
		.kind = present::core::ScreenCapture::Kind::Window, .windowTitle = "Terminal"};
	changes = 0;
	deck.setSlide(0, withCapture);

	EXPECT_EQ(changes, 1);
	EXPECT_TRUE(nav.hasScreenCapture());
	EXPECT_EQ(nav.screenCaptureDescription(), "Window: Terminal");
	EXPECT_EQ(nav.screenCaptureBounds(), present::core::ScreenCapture::kDefaultBounds.toRectF());
	nav.next();
	EXPECT_FALSE(nav.hasScreenCapture());
	EXPECT_TRUE(nav.screenCaptureBounds().isNull());
}

TEST_F(SlideNavigatorTest, ExposesCurrentSlidesVideo)
{
	EXPECT_FALSE(nav.hasVideo());
	EXPECT_TRUE(nav.videoBounds().isNull());

	Slide withVideo = deck.slide(0);
	withVideo.video = present::core::Video{
		.location = QUrl("https://example.com/clip.mp4"),
		.bounds = {.x = 0.1, .y = 0.2, .width = 0.3, .height = 0.4}};
	deck.setSlide(0, withVideo);

	EXPECT_TRUE(nav.hasVideo());
	EXPECT_EQ(nav.videoBounds(), QRectF(0.1, 0.2, 0.3, 0.4));
}

namespace {

/// A slide whose code listings define steps `stepNumbers` (author's numbering).
Slide slideWithSteps(const char* title, std::vector<int> stepNumbers) {
    Slide s = slide(title);
    present::core::SourceCode listing;
    for (int number : stepNumbers) {
        listing.highlights.push_back({.step = number, .lines = {{1, 1}}});
    }
    s.code.push_back(listing);
    return s;
}

} // namespace

TEST_F(SlideNavigatorTest, NextWalksThroughStepsBeforeTheNextSlide) {
    deck.setSlide(0, slideWithSteps("A", {10, 20}));
    int navigations = 0;
    QObject::connect(&nav, &SlideNavigator::navigated, [&] { ++navigations; });
    EXPECT_EQ(nav.stepCount(), 2);
    EXPECT_EQ(nav.stepIndex(), 0);
    EXPECT_EQ(nav.step(), 0);

    nav.next();
    EXPECT_EQ(nav.currentIndex(), 0);
    EXPECT_EQ(nav.stepIndex(), 1);
    EXPECT_EQ(nav.step(), 10) << "the author's step number";
    nav.next();
    EXPECT_EQ(nav.step(), 20);
    nav.next();
    EXPECT_EQ(nav.currentIndex(), 1);
    EXPECT_EQ(nav.stepIndex(), 0);
    EXPECT_EQ(nav.stepCount(), 0);
    EXPECT_EQ(navigations, 3);
}

TEST_F(SlideNavigatorTest, PreviousStepsBackThenShowsThePreviousSlideFullyStepped) {
    deck.setSlide(0, slideWithSteps("A", {1, 2, 3}));
    nav.setCurrentIndex(1);
    nav.previous();
    EXPECT_EQ(nav.currentIndex(), 0);
    EXPECT_EQ(nav.stepIndex(), 3) << "as the slide looked when we left it";
    nav.previous();
    EXPECT_EQ(nav.stepIndex(), 2);
    nav.previous();
    nav.previous();
    EXPECT_EQ(nav.stepIndex(), 0);
    nav.previous();
    EXPECT_EQ(nav.currentIndex(), 0) << "nowhere before the first step of the first slide";
}

TEST_F(SlideNavigatorTest, SlideJumpsStartAtStepZero) {
    deck.setSlide(1, slideWithSteps("B", {1, 2}));
    nav.nextSlide();
    EXPECT_EQ(nav.currentIndex(), 1);
    EXPECT_EQ(nav.stepIndex(), 0);
    nav.next();
    nav.nextSlide();
    EXPECT_EQ(nav.currentIndex(), 2);
    nav.previousSlide();
    EXPECT_EQ(nav.stepIndex(), 0);
    nav.next();
    nav.setCurrentIndex(0);
    nav.setCurrentIndex(1);
    EXPECT_EQ(nav.stepIndex(), 0);
}

TEST_F(SlideNavigatorTest, EditingKeepsTheStepWithoutNavigating) {
    deck.setSlide(0, slideWithSteps("A", {1, 2, 3}));
    nav.next();
    nav.next();
    int navigations = 0;
    QObject::connect(&nav, &SlideNavigator::navigated, [&] { ++navigations; });

    deck.setSlide(0, slideWithSteps("A2", {1, 2, 3}));
    EXPECT_EQ(nav.stepIndex(), 2);
    deck.setSlide(0, slideWithSteps("A3", {5}));
    EXPECT_EQ(nav.stepIndex(), 1) << "clamped when steps go away";
    EXPECT_EQ(navigations, 0);
}

TEST_F(SlideNavigatorTest, InsertingBeforeKeepsTheStep) {
    deck.setSlide(1, slideWithSteps("B", {1, 2}));
    nav.setCurrentIndex(1);
    nav.next();
    deck.insertSlide(0, slide("Intro"));
    EXPECT_EQ(nav.title(), "B");
    EXPECT_EQ(nav.stepIndex(), 1);
}

TEST_F(SlideNavigatorTest, ExposesCodeListings) {
    EXPECT_EQ(nav.codeCount(), 0);
    Slide withCode = deck.slide(0);
    withCode.code.push_back({.bounds = {.x = 0.1, .y = 0.2, .width = 0.3, .height = 0.4}});
    withCode.code.push_back({});
    deck.setSlide(0, withCode);
    EXPECT_EQ(nav.codeCount(), 2);
    ASSERT_EQ(nav.codeBounds().size(), 2);
    EXPECT_EQ(nav.codeBounds()[0].toRectF(), QRectF(0.1, 0.2, 0.3, 0.4));
}
