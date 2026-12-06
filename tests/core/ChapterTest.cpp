// Chapters: runs of slides started by a slide with a Chapter, and how far
// through one the show is, counted in step positions.
#include "present/core/Presentation.h"
#include "present/core/SlideNavigator.h"

#include <gtest/gtest.h>

using namespace present::core;

namespace {

Slide starts(const QString& title, QString color = {}) {
    return Slide{.chapter = Chapter{.title = title, .color = std::move(color)}};
}

/// A slide with `steps` steps (bullets arriving one at a time).
Slide withSteps(int steps, std::optional<Chapter> chapter = std::nullopt) {
    Slide slide{.chapter = std::move(chapter)};
    BulletList list;
    for (int i = 1; i <= steps; ++i) {
        list.items.push_back(Bullet{.text = QStringLiteral("bullet"), .step = i});
    }
    slide.bullets.push_back(list);
    return slide;
}

} // namespace

TEST(Chapters, NoneBeforeTheFirstChapterStarts) {
    Presentation deck;
    EXPECT_FALSE(deck.chapterAt(0).has_value()) << "an empty deck";
    deck.appendSlide({.title = QStringLiteral("Title slide")});
    deck.appendSlide(starts(QStringLiteral("Intro")));
    EXPECT_FALSE(deck.chapterAt(0).has_value());
    EXPECT_TRUE(deck.chapterAt(1).has_value());
    EXPECT_FALSE(deck.chapterAt(2).has_value()) << "past the end";
}

TEST(Chapters, RunUntilTheNextOneStarts) {
    Presentation deck;
    deck.appendSlide(starts(QStringLiteral("Intro")));
    deck.appendSlide({});
    deck.appendSlide({});
    deck.appendSlide(starts(QStringLiteral("Details")));
    deck.appendSlide({});

    const auto intro = deck.chapterAt(2);
    ASSERT_TRUE(intro.has_value());
    EXPECT_EQ(intro->title, QStringLiteral("Intro"));
    EXPECT_EQ(intro->number, 1);
    EXPECT_EQ(intro->count, 2);
    EXPECT_EQ(intro->firstSlide, 0);
    EXPECT_EQ(intro->lastSlide, 2);

    const auto details = deck.chapterAt(4);
    ASSERT_TRUE(details.has_value());
    EXPECT_EQ(details->title, QStringLiteral("Details"));
    EXPECT_EQ(details->number, 2);
    EXPECT_EQ(details->firstSlide, 3);
    EXPECT_EQ(details->lastSlide, 4);
}

TEST(Chapters, ProgressCountsStepPositions) {
    Presentation deck;
    // Positions: 1 + 3 (two steps) + 1 = 5.
    deck.appendSlide(starts(QStringLiteral("Intro")));
    deck.appendSlide(withSteps(2));
    deck.appendSlide({});
    deck.appendSlide(starts(QStringLiteral("Next")));

    auto at = [&](int slide, int step) { return deck.chapterAt(slide, step).value(); };
    EXPECT_EQ(at(0, 0).position, 1);
    EXPECT_EQ(at(0, 0).positions, 5);
    EXPECT_DOUBLE_EQ(at(0, 0).fraction(), 0.2);
    EXPECT_EQ(at(1, 0).position, 2);
    EXPECT_EQ(at(1, 1).position, 3);
    EXPECT_EQ(at(1, 2).position, 4);
    EXPECT_EQ(at(1, 9).position, 4) << "a step past the last counts as the last";
    EXPECT_EQ(at(2, 0).position, 5);
    EXPECT_DOUBLE_EQ(at(2, 0).fraction(), 1.0) << "full on the chapter's last step";

    EXPECT_DOUBLE_EQ(at(3, 0).fraction(), 1.0) << "a one-slide chapter is full at once";
}

TEST(Chapters, ColourIsTheChaptersOwnElseThePalettes) {
    Presentation deck;
    deck.setChapterColors({QStringLiteral("red"), QStringLiteral("green")});
    deck.appendSlide(starts(QStringLiteral("A")));
    deck.appendSlide(starts(QStringLiteral("B"), QStringLiteral("#123456")));
    deck.appendSlide(starts(QStringLiteral("C")));
    deck.appendSlide({});

    EXPECT_EQ(deck.chapterAt(0)->color, QStringLiteral("red"));
    EXPECT_EQ(deck.chapterAt(1)->color, QStringLiteral("#123456"));
    EXPECT_EQ(deck.chapterAt(3)->color, QStringLiteral("red")) << "chapter 3: round again";

    deck.setChapterColors({});
    EXPECT_EQ(deck.chapterAt(0)->color, defaultChapterColors().front()) << "never no colour";
}

TEST(Chapters, DefaultPaletteHasDistinctColours) {
    const QStringList colors = defaultChapterColors();
    EXPECT_GE(colors.size(), 6);
    EXPECT_EQ(QSet<QString>(colors.begin(), colors.end()).size(), colors.size());
}

TEST(Chapters, PlaceholderNamesTheChapter) {
    EXPECT_EQ(expandPlaceholders(QStringLiteral("Talk · {chapter}"), {.chapter = QStringLiteral("Intro")}),
              QStringLiteral("Talk · Intro"));
}

TEST(Chapters, NavigatorFollowsStepsAndEditsElsewhere) {
    Presentation deck;
    deck.appendSlide(starts(QStringLiteral("Intro")));
    deck.appendSlide(withSteps(1));
    SlideNavigator navigator(&deck);

    QVariantMap chapter = navigator.chapter();
    EXPECT_EQ(chapter.value(QStringLiteral("title")).toString(), QStringLiteral("Intro"));
    EXPECT_EQ(chapter.value(QStringLiteral("positions")).toInt(), 3);
    EXPECT_DOUBLE_EQ(chapter.value(QStringLiteral("fraction")).toDouble(), 1.0 / 3.0);
    EXPECT_EQ(navigator.look()[QStringLiteral("footer")].toMap()[QStringLiteral("chapterBar")]
                  .toMap()[QStringLiteral("visible")].toBool(),
              true);

    navigator.next();
    navigator.next();
    EXPECT_DOUBLE_EQ(navigator.chapter().value(QStringLiteral("fraction")).toDouble(), 1.0);

    // Adding a slide to the chapter, after the current one, changes the
    // current slide's progress: views must hear about it.
    navigator.first();
    int looks = 0;
    QObject::connect(&navigator, &SlideNavigator::lookChanged, [&] { ++looks; });
    deck.appendSlide({});
    EXPECT_GT(looks, 0);
    EXPECT_EQ(navigator.chapter().value(QStringLiteral("positions")).toInt(), 4);

    looks = 0;
    deck.setSlide(2, starts(QStringLiteral("Later")));
    EXPECT_GT(looks, 0);
    EXPECT_EQ(navigator.chapter().value(QStringLiteral("count")).toInt(), 2);
}
