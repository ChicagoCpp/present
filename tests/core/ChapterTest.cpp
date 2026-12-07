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

TEST(Chapters, TheSameTitleAgainContinuesTheChapter) {
    Presentation deck;
    deck.appendSlide(starts(QStringLiteral("Features"), QStringLiteral("teal")));
    deck.appendSlide(starts(QStringLiteral("Features"), QStringLiteral("ignored")));
    deck.appendSlide({});
    deck.appendSlide(starts(QStringLiteral("Features"))); // still the same, after a gap
    deck.appendSlide(starts(QStringLiteral("Choices")));
    deck.appendSlide(starts(QString()));
    deck.appendSlide(starts(QString()));

    EXPECT_TRUE(deck.startsChapter(0));
    EXPECT_FALSE(deck.startsChapter(1));
    EXPECT_FALSE(deck.startsChapter(2)) << "no chapter of its own";
    EXPECT_FALSE(deck.startsChapter(3));
    EXPECT_TRUE(deck.startsChapter(4));
    EXPECT_TRUE(deck.startsChapter(5));
    EXPECT_TRUE(deck.startsChapter(6)) << "untitled chapters are each their own";

    const auto features = deck.chapterAt(3).value();
    EXPECT_EQ(features.firstSlide, 0);
    EXPECT_EQ(features.lastSlide, 3);
    EXPECT_EQ(features.color, QStringLiteral("teal")) << "the first slide's chapter decides";
    EXPECT_EQ(deck.chapterAt(4)->number, 2);
    EXPECT_EQ(deck.chapterAt(4)->count, 4);
}

TEST(ChapterIndex, ListsTheChaptersOtherSlidesAndWhichIsShown) {
    Presentation deck;
    deck.appendSlide({.title = QStringLiteral("Before")});
    deck.appendSlide({.chapter = Chapter{.title = QStringLiteral("Features"), .index = ChapterIndex{}},
                      .title = QStringLiteral("Feature Ideas")});
    deck.appendSlide({.chapter = Chapter{.title = QStringLiteral("Features")}, .title = QStringLiteral("Bullets")});
    deck.appendSlide({.title = QStringLiteral("Screen Capture"), .indexLabel = QStringLiteral("Capture")});
    deck.appendSlide({.title = QStringLiteral("An aside"), .indexLabel = QString()});
    deck.appendSlide({.title = QStringLiteral("Video")});
    deck.appendSlide(starts(QStringLiteral("Choices")));

    EXPECT_FALSE(deck.chapterIndexAt(0).has_value()) << "in no chapter";
    EXPECT_FALSE(deck.chapterIndexAt(6).has_value()) << "a chapter without an index";

    const auto opening = deck.chapterIndexAt(1).value();
    EXPECT_TRUE(opening.opening);
    EXPECT_EQ(opening.current, -1) << "the index slide isn't listed";
    EXPECT_EQ(opening.entries, (std::vector<ChapterIndexEntry>{{.slide = 2, .label = QStringLiteral("Bullets")},
                                                                {.slide = 3, .label = QStringLiteral("Capture")},
                                                                {.slide = 5, .label = QStringLiteral("Video")}}))
        << "titles, a shorter label, and the aside left out";

    EXPECT_FALSE(deck.chapterIndexAt(3)->opening);
    EXPECT_EQ(deck.chapterIndexAt(3)->current, 1);
    EXPECT_EQ(deck.chapterIndexAt(4)->current, -1) << "left out: nothing highlighted";
    EXPECT_EQ(deck.chapterIndexAt(5)->current, 2);

    Slide first = deck.slide(1);
    first.chapter->index->listsOpeningSlide = true;
    deck.setSlide(1, first);
    EXPECT_EQ(deck.chapterIndexAt(1)->current, 0);
    EXPECT_EQ(deck.chapterIndexAt(1)->entries.front().label, QStringLiteral("Feature Ideas"));
}

TEST(ChapterIndex, NavigatorGivesTheOpeningOrColumnLook) {
    Presentation deck;
    ChapterIndex index;
    index.openingSize = 60.0;
    deck.appendSlide({.chapter = Chapter{.title = QStringLiteral("Features"), .color = QStringLiteral("#10b981"),
                                         .index = index},
                      .title = QStringLiteral("Feature Ideas")});
    deck.appendSlide({.title = QStringLiteral("Bullets")});
    SlideNavigator navigator(&deck);

    QVariantMap shown = navigator.chapterIndex();
    EXPECT_TRUE(shown.value(QStringLiteral("opening")).toBool());
    EXPECT_EQ(shown.value(QStringLiteral("bounds")).toRectF(), index.openingBounds.toRectF());
    EXPECT_DOUBLE_EQ(shown.value(QStringLiteral("style")).toMap().value(QStringLiteral("size")).toDouble(), 60.0);
    EXPECT_EQ(shown.value(QStringLiteral("highlightColor")).toString(), QStringLiteral("#10b981"))
        << "the chapter's colour";
    EXPECT_EQ(shown.value(QStringLiteral("entries")).toStringList(), QStringList{QStringLiteral("Bullets")});

    navigator.next();
    shown = navigator.chapterIndex();
    EXPECT_FALSE(shown.value(QStringLiteral("opening")).toBool());
    EXPECT_EQ(shown.value(QStringLiteral("bounds")).toRectF(), index.bounds.toRectF());
    EXPECT_DOUBLE_EQ(shown.value(QStringLiteral("style")).toMap().value(QStringLiteral("size")).toDouble(),
                     index.style.size);
    EXPECT_EQ(shown.value(QStringLiteral("current")).toInt(), 0);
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
