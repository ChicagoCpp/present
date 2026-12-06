#include "present/core/Presentation.h"
#include "present/core/SlideNavigator.h"
#include "present/core/SlideTemplate.h"

#include <QVariantList>

#include <gtest/gtest.h>

using namespace present::core;

namespace {

QVariantMap map(const QVariant& value) {
    return value.toMap();
}

} // namespace

TEST(SlideTemplate, ExpandsPlaceholders) {
    const PlaceholderValues values{
        .slide = 3, .count = 12, .title = "Intro", .stepIndex = 2, .stepCount = 4, .date = QDate(2026, 12, 6)};
    EXPECT_EQ(expandPlaceholders("{slide} / {count}{steps}", values), "3 / 12  ·  2/4");
    EXPECT_EQ(expandPlaceholders("{title}: step {step} of {stepCount}", values), "Intro: step 2 of 4");
    EXPECT_EQ(expandPlaceholders("{unknown} stays", values), "{unknown} stays");
    EXPECT_TRUE(expandPlaceholders("{date}", values).contains("2026"));
}

TEST(SlideTemplate, StepsPlaceholderIsEmptyWithoutSteps) {
    EXPECT_EQ(expandPlaceholders("{slide}{steps}", {.slide = 1, .count = 1}), "1");
}

TEST(SlideTemplate, TitlesKeepTheirBraces) {
    EXPECT_EQ(expandPlaceholders("{title}", {.slide = 7, .title = "Using {slide}"}), "Using {slide}");
}

TEST(SlideTemplate, ToVariantForQml) {
    SlideTemplate t;
    t.fontFamily = "Inter";
    t.title.style.fontFamily = "Georgia";
    t.decorations = {
        Shape{.kind = Shape::Kind::Ellipse, .fill = "red"},
        Picture{.location = QUrl("file:///logo.svg"), .fit = ImageFit::Cover},
        Label{.text = "Slide {slide}", .style = {.align = HAlign::Right}},
    };
    t.footer.visible = false;

    const QVariantMap look = toVariant(t, {.slide = 5, .count = 9});
    EXPECT_EQ(map(map(look["title"])["style"])["fontFamily"], "Georgia");
    EXPECT_EQ(map(map(look["body"])["style"])["fontFamily"], "Inter") << "falls back to the template's font";

    const QVariantList decorations = look["decorations"].toList();
    ASSERT_EQ(decorations.size(), 3);
    EXPECT_EQ(map(decorations[0])["kind"], "ellipse");
    EXPECT_EQ(map(decorations[0])["fill"], "red");
    EXPECT_EQ(map(decorations[1])["kind"], "picture");
    EXPECT_EQ(map(decorations[1])["fit"], "cover");
    EXPECT_EQ(map(decorations[1])["location"], "file:///logo.svg");
    EXPECT_EQ(map(decorations[2])["text"], "Slide 5");
    EXPECT_EQ(map(map(decorations[2])["style"])["align"], "right");

    EXPECT_FALSE(map(look["footer"])["visible"].toBool());
    EXPECT_EQ(map(look["footer"])["right"], "5 / 9");
}

TEST(SlideTemplate, BackdropsGoToQmlWithTheirStyle) {
    SlideTemplate t;
    t.title.style.backdrop = {.color = "#0f172a", .opacity = 0.5, .padding = 12, .fitToText = true};
    const QVariantMap backdrop = map(map(map(toVariant(t, {})["title"])["style"])["backdrop"]);
    EXPECT_EQ(backdrop["color"], "#0f172a");
    EXPECT_DOUBLE_EQ(backdrop["opacity"].toDouble(), 0.5);
    EXPECT_DOUBLE_EQ(backdrop["padding"].toDouble(), 12.0);
    EXPECT_TRUE(backdrop["fitToText"].toBool());
    EXPECT_EQ(map(map(map(toVariant(t, {})["body"])["style"])["backdrop"])["color"], "")
        << "no backdrop unless asked for";
}

TEST(SlideTemplate, MinimumSizeIsAScaleOfTheSize) {
    SlideTemplate t;
    t.title.style.size = 100;
    t.title.style.minimumScale = 0.5;
    EXPECT_DOUBLE_EQ(map(map(toVariant(t, {})["title"])["style"])["minimumSize"].toDouble(), 50.0);
}

TEST(PresentationTemplates, ANewDeckHasTheBuiltInDefault) {
    Presentation deck;
    EXPECT_EQ(deck.templateKeys(), QStringList{"default"});
    EXPECT_EQ(deck.defaultTemplateKey(), "default");
    EXPECT_EQ(deck.templateFor(Slide{}), SlideTemplate{});
}

TEST(PresentationTemplates, SlidesUseTheirTemplateElseTheDefault) {
    Presentation deck;
    SlideTemplate dark;
    dark.background.color = "black";
    SlideTemplate light;
    light.background.color = "white";
    deck.setTemplate("dark", dark);
    deck.setTemplate("light", light);
    deck.setDefaultTemplateKey("light");

    EXPECT_EQ(deck.templateFor(Slide{.templateKey = "dark"}).background.color, "black");
    EXPECT_EQ(deck.templateFor(Slide{}).background.color, "white");
    EXPECT_EQ(deck.templateFor(Slide{.templateKey = "missing"}).background.color, "white");

    deck.removeTemplate("light");
    EXPECT_EQ(deck.templateFor(Slide{}), SlideTemplate{}) << "no default: the built-in look";
}

TEST(PresentationTemplates, ChangesAreSignalledOnce) {
    Presentation deck;
    int changes = 0;
    QObject::connect(&deck, &Presentation::templatesChanged, [&] { ++changes; });
    SlideTemplate t;
    t.fontFamily = "Inter";
    deck.setTemplate("a", t);
    deck.setTemplate("a", t); // the same again: no change
    deck.setDefaultTemplateKey("a");
    EXPECT_FALSE(deck.removeTemplate("nope"));
    deck.removeTemplate("a");
    EXPECT_EQ(changes, 3);
}

TEST(PresentationTemplates, TheNavigatorsLookFollowsSlidesStepsAndTemplates) {
    Presentation deck;
    SlideTemplate t;
    t.footer.right = "{slide}{steps}";
    deck.setTemplate("t", t);
    Slide slide{.templateKey = "t"};
    slide.code.push_back({.text = "x", .highlights = highlights(u"1: 1")});
    deck.appendSlide(slide);
    SlideNavigator nav(&deck);
    int changes = 0;
    QObject::connect(&nav, &SlideNavigator::lookChanged, [&] { ++changes; });

    EXPECT_EQ(map(nav.look()["footer"])["right"], "1  ·  0/1");
    nav.next();
    EXPECT_EQ(map(nav.look()["footer"])["right"], "1  ·  1/1");

    t.background.color = "navy";
    deck.setTemplate("t", t);
    EXPECT_EQ(map(nav.look()["background"])["color"], "navy");
    EXPECT_GE(changes, 2);
}
