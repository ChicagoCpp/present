// Bulleted lists, their short form, transitions and typing markup in.
#include "present/core/BulletList.h"
#include "present/core/Markup.h"
#include "present/core/Presentation.h"
#include "present/core/SlideNavigator.h"
#include "present/core/Transition.h"

#include <QVariantList>

#include <gtest/gtest.h>

using namespace present::core;

namespace {

/// Each bullet as "step/level/kind text", for readable expectations.
std::vector<QString> describe(const std::vector<Bullet>& items) {
    std::vector<QString> result;
    for (const Bullet& b : items) {
        result.push_back(QStringLiteral("%1/%2/%3 %4")
                             .arg(b.step)
                             .arg(b.level)
                             .arg(transitionKindName(b.transition.kind), b.text));
    }
    return result;
}

} // namespace

TEST(Transition, KindsHaveShortNames) {
    EXPECT_EQ(transitionKindName(Transition::Kind::SlideFromLeft), "left");
    EXPECT_EQ(transitionKindName(Transition::Kind::Type), "type");
    EXPECT_EQ(transitionKind(u"Fade"), Transition::Kind::Fade);
    EXPECT_EQ(transitionKind(u"bottom"), Transition::Kind::SlideFromBottom);
    EXPECT_FALSE(transitionKind(u"spin").has_value());
    EXPECT_EQ(toVariant(Transition{.kind = Transition::Kind::Fade, .durationMs = 250})["durationMs"], 250);
}

TEST(Bullets, EachLineIsABulletAtTheNextStep) {
    EXPECT_EQ(describe(bullets(u"one\ntwo\n\nthree")),
              (std::vector<QString>{"1/0/none one", "2/0/none two", "3/0/none three"}));
}

TEST(Bullets, IndentSetsTheLevelAndMarkersAreOptional) {
    EXPECT_EQ(describe(bullets(u"- top\n  - under\n\t* also under\n    • deeper")),
              (std::vector<QString>{"1/0/none top", "2/1/none under", "3/1/none also under",
                                    "4/2/none deeper"}));
}

TEST(Bullets, BracketsSetStepAndTransition) {
    const Transition fade{.kind = Transition::Kind::Fade};
    EXPECT_EQ(describe(bullets(u"[0] always\n[type] typed\n[5 left] later\nnext\n- [right] marker first", fade)),
              (std::vector<QString>{"0/0/fade always", "1/0/type typed", "5/0/left later",
                                    "6/0/fade next", "7/0/right marker first"}));
}

TEST(Bullets, FirstStepAndTheDefaultTransition) {
    const auto items = bullets(u"a\nb", {.kind = Transition::Kind::Type, .charactersPerSecond = 12}, 3);
    ASSERT_EQ(items.size(), 2u);
    EXPECT_EQ(items[0].step, 3);
    EXPECT_EQ(items[1].step, 4);
    EXPECT_DOUBLE_EQ(items[1].transition.charactersPerSecond, 12.0);
}

TEST(Bullets, MarkupIsKept) {
    EXPECT_EQ(bullets(u"Use <b>steps</b> &amp; more")[0].text, "Use <b>steps</b> &amp; more");
}

TEST(Markup, CountsWhatShows) {
    EXPECT_EQ(visibleLength(u"plain"), 5);
    EXPECT_EQ(visibleLength(u"a <b>bold</b> word"), 11);
    EXPECT_EQ(visibleLength(u"x &amp; y &#8226;"), 7);
    EXPECT_EQ(visibleLength(u"fish & chips"), 12) << "a lone & is a character";
    EXPECT_EQ(visibleLength(u"<font color=\"red\"></font>"), 0);
}

TEST(Markup, PrefixesKeepTheirTags) {
    const QString text = "a <b>bold</b> &amp; more";
    EXPECT_EQ(visiblePrefix(text, 0), "");
    EXPECT_EQ(visiblePrefix(text, 3), "a <b>b");
    EXPECT_EQ(visiblePrefix(text, 6), "a <b>bold</b>");
    EXPECT_EQ(visiblePrefix(text, 8), "a <b>bold</b> &amp;");
    EXPECT_EQ(visiblePrefix(text, 100), text);
    EXPECT_EQ(visiblePrefix(u"<i>x</i>", 0), "<i>") << "tags before the first character come along";
}

TEST(Bullets, StepsOfTheSlideIncludeBullets) {
    Slide slide;
    slide.bullets.push_back({.items = bullets(u"[0] a\nb\nc")});
    slide.code.push_back({.highlights = highlights(u"2: 1 | 5: 2")});
    EXPECT_EQ(slide.steps(), (std::vector<int>{1, 2, 5}));
}

TEST(Bullets, TheNavigatorFillsInTheTemplatesBodyBoxAndStyle) {
    Presentation deck;
    SlideTemplate look;
    look.fontFamily = "Inter";
    look.body.bounds = {.x = 0.1, .y = 0.3, .width = 0.5, .height = 0.5};
    look.body.style.color = "#123456";
    deck.setTemplate("default", look);

    Slide slide;
    slide.bullets.push_back({.items = bullets(u"one\n  two")});
    TextStyle own;
    own.color = "red";
    slide.bullets.push_back({.items = bullets(u"x"), .bounds = PageRect{0, 0, 1, 1}, .style = own});
    deck.appendSlide(slide);
    SlideNavigator nav(&deck);

    const QVariantList lists = nav.bulletLists();
    ASSERT_EQ(lists.size(), 2);
    const QVariantMap first = lists[0].toMap();
    EXPECT_EQ(first["bounds"].toRectF(), QRectF(0.1, 0.3, 0.5, 0.5));
    EXPECT_EQ(first["style"].toMap()["color"], "#123456");
    EXPECT_EQ(first["style"].toMap()["fontFamily"], "Inter");
    const QVariantList items = first["items"].toList();
    ASSERT_EQ(items.size(), 2);
    EXPECT_EQ(items[1].toMap()["level"], 1);
    EXPECT_EQ(items[1].toMap()["step"], 2);
    EXPECT_EQ(items[1].toMap()["transition"].toMap()["kind"], "none");

    const QVariantMap second = lists[1].toMap();
    EXPECT_EQ(second["bounds"].toRectF(), QRectF(0, 0, 1, 1));
    EXPECT_EQ(second["style"].toMap()["color"], "red");
    EXPECT_EQ(second["style"].toMap()["fontFamily"], "Inter") << "the template's font when the style names none";
}
