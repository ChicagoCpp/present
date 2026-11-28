#include "present/core/Presentation.h"

#include <gtest/gtest.h>

using present::core::Presentation;
using present::core::Slide;

namespace {

Slide slide(const char* title) {
    return {.title = QString::fromUtf8(title), .body = {}, .notes = {}};
}

} // namespace

TEST(Presentation, StartsEmpty) {
    Presentation deck;
    EXPECT_EQ(deck.count(), 0);
    EXPECT_EQ(deck.rowCount(), 0);
    EXPECT_FALSE(deck.isValidIndex(0));
}

TEST(Presentation, AppendAndInsertKeepOrder) {
    Presentation deck;
    deck.appendSlide(slide("A"));
    deck.appendSlide(slide("C"));
    deck.insertSlide(1, slide("B"));

    ASSERT_EQ(deck.count(), 3);
    EXPECT_EQ(deck.slide(0).title, "A");
    EXPECT_EQ(deck.slide(1).title, "B");
    EXPECT_EQ(deck.slide(2).title, "C");
}

TEST(Presentation, InsertClampsOutOfRangeIndex) {
    Presentation deck;
    deck.insertSlide(99, slide("A"));
    deck.insertSlide(-5, slide("B"));
    EXPECT_EQ(deck.slide(0).title, "B");
    EXPECT_EQ(deck.slide(1).title, "A");
}

TEST(Presentation, RemoveRejectsInvalidIndex) {
    Presentation deck;
    deck.appendSlide(slide("A"));
    EXPECT_FALSE(deck.removeSlide(1));
    EXPECT_TRUE(deck.removeSlide(0));
    EXPECT_EQ(deck.count(), 0);
}

TEST(Presentation, ExposesRolesForQml) {
    Presentation deck;
    deck.appendSlide({.title = "T", .body = "B", .notes = "N"});
    const QModelIndex i = deck.index(0);

    EXPECT_EQ(deck.data(i, Presentation::TitleRole).toString(), "T");
    EXPECT_EQ(deck.data(i, Presentation::BodyRole).toString(), "B");
    EXPECT_EQ(deck.data(i, Presentation::NotesRole).toString(), "N");
    EXPECT_EQ(deck.data(i, Qt::DisplayRole).toString(), "T");
    EXPECT_EQ(deck.roleNames().value(Presentation::TitleRole), "title");
}

TEST(Presentation, SetDataEmitsDataChangedOnlyOnRealChange) {
    Presentation deck;
    deck.appendSlide(slide("Old"));
    int changes = 0;
    QObject::connect(&deck, &Presentation::dataChanged, [&] { ++changes; });

    EXPECT_TRUE(deck.setData(deck.index(0), "New", Presentation::TitleRole));
    EXPECT_TRUE(deck.setData(deck.index(0), "New", Presentation::TitleRole)); // no-op
    EXPECT_EQ(changes, 1);
    EXPECT_EQ(deck.slide(0).title, "New");
}

TEST(Presentation, CountChangedFiresOnInsertAndRemove) {
    Presentation deck;
    int notifications = 0;
    QObject::connect(&deck, &Presentation::countChanged, [&] { ++notifications; });
    deck.appendSlide(slide("A"));
    deck.removeSlide(0);
    EXPECT_EQ(notifications, 2);
}
