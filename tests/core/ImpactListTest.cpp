// Impact lists (items landing one per step, placed, sized and turned, each
// drawn by an item template) and item templates' fields.
#include "present/core/ImpactList.h"
#include "present/core/ItemTemplate.h"
#include "present/core/Presentation.h"
#include "present/core/SlideNavigator.h"

#include <gtest/gtest.h>

#include <cmath>
#include <set>

using namespace present::core;

TEST(ImpactShortForm, FieldsAndTheUnnamedText) {
    const auto items = impacts(u"author: Dana | handle: @dana | Finally, live demos!\n"
                               u"\n"
                               u"Just text, no fields");
    ASSERT_EQ(items.size(), 2u);
    EXPECT_EQ(items[0].fields.value("author"), QStringLiteral("Dana"));
    EXPECT_EQ(items[0].fields.value("handle"), QStringLiteral("@dana"));
    EXPECT_EQ(items[0].fields.value("text"), QStringLiteral("Finally, live demos!"));
    EXPECT_EQ(items[0].step, 1);
    EXPECT_EQ(items[1].fields.value("text"), QStringLiteral("Just text, no fields"));
    EXPECT_EQ(items[1].step, 2) << "each at the step after the one before";
    EXPECT_FALSE(items[0].position.has_value()) << "no position: scattered";
}

TEST(ImpactShortForm, BracketsSetStepKindAndPlacement) {
    const auto items = impacts(u"[5 slam @0.3,0.4 r-6 x1.5] author: Sam | Ship it\n"
                               u"[pop] Next\n"
                               u"[0] From the start");
    ASSERT_EQ(items.size(), 3u);
    EXPECT_EQ(items[0].step, 5);
    EXPECT_EQ(items[0].kind, Transition::Kind::Slam);
    ASSERT_TRUE(items[0].position.has_value());
    EXPECT_DOUBLE_EQ(items[0].position->x(), 0.3);
    EXPECT_DOUBLE_EQ(items[0].position->y(), 0.4);
    EXPECT_EQ(items[0].rotation, -6.0);
    EXPECT_DOUBLE_EQ(items[0].scale, 1.5);
    EXPECT_FALSE(items[0].transition.has_value()) << "the template's timing and sound are kept";
    EXPECT_EQ(items[1].step, 6);
    EXPECT_EQ(items[1].kind, Transition::Kind::Pop);
    EXPECT_EQ(items[2].step, 0);
}

TEST(ImpactShortForm, PipesColonsAndUrlsInValues) {
    const auto items = impacts(u"text: a \\| b | link: https://example.com/x | Meet at 12:30");
    ASSERT_EQ(items.size(), 1u);
    EXPECT_EQ(items[0].fields.value("link"), QStringLiteral("https://example.com/x"));
    EXPECT_EQ(items[0].fields.value("text"), QStringLiteral("Meet at 12:30"))
        << "the unnamed part is the text (the last one given wins)";

    const auto escaped = impacts(u"text: a \\| b");
    EXPECT_EQ(escaped[0].fields.value("text"), QStringLiteral("a | b"));
}

TEST(Scatter, SpreadOverTheAreaAndRepeatable) {
    const PageRect area{.x = 0.2, .y = 0.3, .width = 0.6, .height = 0.5};
    const auto places = scatter(6, area, 8.0, 42);
    ASSERT_EQ(places.size(), 6u);
    for (const Placement& place : places) {
        EXPECT_GE(place.position.x(), area.x);
        EXPECT_LE(place.position.x(), area.x + area.width);
        EXPECT_GE(place.position.y(), area.y);
        EXPECT_LE(place.position.y(), area.y + area.height);
        EXPECT_LE(std::abs(place.rotation), 8.0);
    }
    EXPECT_EQ(scatter(6, area, 8.0, 42), places) << "the same seed, the same places";
    EXPECT_NE(scatter(6, area, 8.0, 43), places);
    EXPECT_TRUE(scatter(0, area, 8.0, 1).empty());

    // Each in a cell of its own: no two items in the same place.
    for (size_t i = 0; i < places.size(); ++i) {
        for (size_t j = i + 1; j < places.size(); ++j) {
            const QPointF d = places[i].position - places[j].position;
            EXPECT_GT(std::hypot(d.x(), d.y()), 0.03) << i << " and " << j;
        }
    }
}

TEST(Scatter, CellsShapedLikeTheItems) {
    // A 16:9 area: square items get 3 columns of 2; cards 3.5 times as wide
    // as tall get 2 columns of 3, so they overlap less.
    const PageRect page{.x = 0.0, .y = 0.0, .width = 1.0, .height = 1.0};
    auto columnsUsed = [](const std::vector<Placement>& places, int columns) {
        std::set<int> used;
        for (const Placement& place : places) {
            used.insert(int(place.position.x() * columns));
        }
        return used.size();
    };
    EXPECT_EQ(columnsUsed(scatter(6, page, 0.0, 7, 1.0), 3), 3u);
    const auto cards = scatter(6, page, 0.0, 7, 3.5);
    EXPECT_EQ(columnsUsed(cards, 2), 2u);
    std::set<int> rows;
    for (const Placement& place : cards) {
        rows.insert(int(place.position.y() * 3));
    }
    EXPECT_EQ(rows.size(), 3u);
}

TEST(Scatter, AnItemsOwnPlacementWins) {
    ImpactList list{.items = impacts(u"one\n[@0.5,0.5 r0] two\nthree")};
    const auto scattered = scatter(3, list.area, list.maxRotation, list.seed);
    const auto placed = placements(list);
    EXPECT_EQ(placed[0], scattered[0]);
    EXPECT_EQ(placed[1], (Placement{.position = QPointF(0.5, 0.5), .rotation = 0.0}));
    EXPECT_EQ(placed[2], scattered[2]);
}

TEST(ItemFields, ExpandedWithDefaultsAndPrefixes) {
    const QMap<QString, QString> fields{{"author", "Dana Q."}, {"likes", "12"}};
    const QMap<QString, QString> defaults{{"handle", "@viewer"}, {"likes", "0"}};
    EXPECT_EQ(expandFields("{author} ({handle}) {likes}", fields, defaults), QStringLiteral("Dana Q. (@viewer) 12"));
    EXPECT_EQ(expandFields("[{missing}]", fields, defaults), QStringLiteral("[]")) << "unknown: empty";
    EXPECT_EQ(expandFields("{author:1}", fields), QStringLiteral("D"));
    EXPECT_EQ(expandFields("{ } {a b} {", fields), QStringLiteral("{ } {a b} {")) << "not fields: kept";
}

TEST(ItemFields, FilledIntoEveryPartKind) {
    const QMap<QString, QString> fields{{"color", "#123456"}, {"name", "Lee"}, {"avatar", "C:/pics/lee.png"}};
    const auto label = std::get<Label>(withFields(Label{.text = "Hi {name}", .style = {.color = "{color}"}}, fields));
    EXPECT_EQ(label.text, QStringLiteral("Hi Lee"));
    EXPECT_EQ(label.style.color, QStringLiteral("#123456"));
    const auto shape = std::get<Shape>(withFields(Shape{.fill = "{color}"}, fields));
    EXPECT_EQ(shape.fill, QStringLiteral("#123456"));
    const auto picture = std::get<Picture>(withFields(Picture{.location = QUrl("{avatar}")}, fields));
    EXPECT_TRUE(picture.location.isLocalFile()) << picture.location.toString().toStdString();
    EXPECT_TRUE(picture.location.toLocalFile().endsWith("pics/lee.png"));
    const auto fixed = std::get<Picture>(withFields(Picture{.location = QUrl("https://x.org/a.png")}, fields));
    EXPECT_EQ(fixed.location, QUrl("https://x.org/a.png")) << "no field: as it was";
}

TEST(ItemTemplates, KeyedInTheDeckWithFallbacks) {
    Presentation deck;
    ItemTemplate comment;
    comment.width = 500;
    deck.setItemTemplate("comment", comment);
    EXPECT_EQ(deck.itemTemplateFor("comment").width, 500);
    EXPECT_EQ(deck.itemTemplateFor("", "comment").width, 500) << "the list's, for an item with none";
    EXPECT_EQ(deck.itemTemplateFor("nope").width, ItemTemplate{}.width) << "built in";
    EXPECT_FALSE(deck.itemTemplateFor("nope").parts.empty()) << "the built-in shows {text}";
}

TEST(ImpactLists, StepsCountAndTheNavigatorDescribesItems) {
    Presentation deck;
    ItemTemplate card;
    card.transition = {.kind = Transition::Kind::Slam, .durationMs = 250, .sound = QUrl("file:///thunk.wav")};
    card.parts = {Label{.text = "{author}"}};
    deck.setItemTemplate("card", card);
    deck.appendSlide({.impacts = {ImpactList{.items = impacts(u"author: A | one\n[pop x2] author: B | two"),
                                             .templateKey = "card"}}});
    EXPECT_EQ(deck.slide(0).steps(), (std::vector<int>{1, 2}));

    SlideNavigator navigator(&deck);
    const QVariantList lists = navigator.impactLists();
    ASSERT_EQ(lists.size(), 1);
    const QVariantList items = lists[0].toMap()["items"].toList();
    ASSERT_EQ(items.size(), 2);
    const QVariantMap first = items[0].toMap();
    const QVariantMap second = items[1].toMap();
    EXPECT_EQ(first["transition"].toMap()["kind"].toString(), QStringLiteral("slam"));
    EXPECT_EQ(first["transition"].toMap()["sound"].toString(), QStringLiteral("file:///thunk.wav"));
    EXPECT_EQ(second["transition"].toMap()["kind"].toString(), QStringLiteral("pop"));
    EXPECT_EQ(second["transition"].toMap()["sound"].toString(), QStringLiteral("file:///thunk.wav"))
        << "a kind from the brackets keeps the template's sound";
    EXPECT_DOUBLE_EQ(second["scale"].toDouble(), 2.0);
    EXPECT_EQ(second["card"].toMap()["parts"].toList()[0].toMap()["text"].toString(), QStringLiteral("B"));
}

TEST(Transitions, SoundAndTheImpactKinds) {
    EXPECT_EQ(transitionKind(u"slam"), Transition::Kind::Slam);
    EXPECT_EQ(transitionKind(u"POP"), Transition::Kind::Pop);
    EXPECT_EQ(transitionKindName(Transition::Kind::Slam), QStringLiteral("slam"));
    const QVariantMap map = toVariant(Transition{.sound = QUrl("file:///a.wav"), .soundVolume = 0.5, .soundDelayMs = 90});
    EXPECT_EQ(map["sound"].toString(), QStringLiteral("file:///a.wav"));
    EXPECT_DOUBLE_EQ(map["soundVolume"].toDouble(), 0.5);
    EXPECT_EQ(map["soundDelayMs"].toInt(), 90);
    EXPECT_TRUE(toVariant(Transition{})["sound"].toString().isEmpty());
}

TEST(Transitions, SplitPartsTheOldSlideWhereItsTold) {
    EXPECT_EQ(transitionKind(u"split"), Transition::Kind::Split);
    EXPECT_EQ(transitionKindName(Transition::Kind::Split), QStringLiteral("split"));
    EXPECT_DOUBLE_EQ(toVariant(Transition{.kind = Transition::Kind::Split})["splitAt"].toDouble(), 0.5);
    const QVariantMap map = toVariant(Transition{.kind = Transition::Kind::Split, .splitAt = 0.3});
    EXPECT_EQ(map["kind"].toString(), QStringLiteral("split"));
    EXPECT_DOUBLE_EQ(map["splitAt"].toDouble(), 0.3);
}
