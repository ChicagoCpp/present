#include "present/core/SpeakerNotes.h"

#include <QString>

#include <gtest/gtest.h>

using namespace present::core;

TEST(SpeakerNotes, AnchorsAreAStepNumberInBracketsAtTheStartOfALine) {
    EXPECT_EQ(notesAnchor(u"[3] the loop"), 3);
    EXPECT_EQ(notesAnchor(u"  [12]"), 12);
    EXPECT_EQ(notesAnchor(u"[0] start"), 0);
    EXPECT_EQ(notesAnchor(u"see [3]"), -1);
    EXPECT_EQ(notesAnchor(u"[x] done"), -1);
    EXPECT_EQ(notesAnchor(u"[] empty"), -1);
    EXPECT_EQ(notesAnchor(u"[-1] negative"), -1);
}

TEST(SpeakerNotes, EachStepGetsItsPartOfTheNotes) {
    const QString notes = "intro\n"      // 0
                          "more intro\n" // 1
                          "[1] one\n"    // 2
                          "[3] three\n"  // 3
                          "still three"; // 4
    EXPECT_EQ(notesForStep(notes, 0), (NotesSection{0, 1})) << "text before any anchor is step 0's";
    EXPECT_EQ(notesForStep(notes, 1), (NotesSection{2, 2}));
    EXPECT_EQ(notesForStep(notes, 2), (NotesSection{2, 2})) << "held until the next anchor's step";
    EXPECT_EQ(notesForStep(notes, 3), (NotesSection{3, 4}));
    EXPECT_EQ(notesForStep(notes, 9), (NotesSection{3, 4}));
}

TEST(SpeakerNotes, NotesThatStartWithAnAnchorHaveNothingForStepZero) {
    EXPECT_TRUE(notesForStep(u"[1] one\n[2] two", 0).isEmpty());
    EXPECT_EQ(notesForStep(u"[1] one\n[2] two", 2), (NotesSection{1, 1}));
}

TEST(SpeakerNotes, AnchorsOutOfOrderStillMatchTheirSteps) {
    EXPECT_EQ(notesForStep(u"[2] two\n[1] one", 1), (NotesSection{1, 1}));
    EXPECT_EQ(notesForStep(u"[2] two\n[1] one", 2), (NotesSection{0, 0}));
}

TEST(SpeakerNotes, NotesWithoutAnchorsAreAllStepZeros) {
    EXPECT_EQ(notesForStep(u"just\nnotes", 4), (NotesSection{0, 1}));
}
