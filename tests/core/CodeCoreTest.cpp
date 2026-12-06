// Code listings and steps: line ranges, step states, layout of hidden
// sections and highlights.
#include "present/core/CodeLayout.h"
#include "present/core/LineRange.h"
#include "present/core/Slide.h"
#include "present/core/SourceCode.h"
#include "present/core/Steps.h"

#include <gtest/gtest.h>

using namespace present::core;

namespace {

std::vector<int> lineNumbers(const std::vector<CodeRow>& rows) {
    std::vector<int> numbers; // 0 for a bar
    for (const CodeRow& row : rows) {
        numbers.push_back(row.kind == CodeRow::Kind::Line ? row.line : 0);
    }
    return numbers;
}

} // namespace

TEST(LineRange, ParsesListsOfLinesAndRanges) {
    EXPECT_EQ(lines(u"3-5, 8,10 - 12"),
              (std::vector<LineRange>{{3, 5}, {8, 8}, {10, 12}}));
    EXPECT_EQ(lines(u"7-4"), (std::vector<LineRange>{{4, 7}})) << "reversed ranges turn around";
    // Not u"": with MSVC, an empty literal as a QStringView warns (C4702) in Qt's headers.
    EXPECT_TRUE(lines(QStringView()).empty());
}

TEST(LineRange, SkipsWhatIsNotALineRange) {
    EXPECT_EQ(lines(u"x, 2, 0, -3, 4-y, 6"), (std::vector<LineRange>{{2, 2}, {6, 6}}));
}

TEST(LineRange, NormalizedClampsSortsAndMerges) {
    EXPECT_EQ(normalized({{8, 9}, {1, 2}, {2, 4}, {6, 6}, {15, 20}, {30, 40}}, 16),
              (std::vector<LineRange>{{1, 4}, {6, 6}, {8, 9}, {15, 16}}));
    EXPECT_EQ(normalized({{3, 4}, {5, 6}}, 10), (std::vector<LineRange>{{3, 6}}))
        << "adjacent ranges merge";
}

TEST(CodeHighlights, ParsesStepsAndLines) {
    EXPECT_EQ(highlights(u"1: 23-24 | 3: 27-34, 40"),
              (std::vector<CodeHighlight>{{1, {{23, 24}}}, {3, {{27, 34}, {40, 40}}}}));
}

TEST(CodeHighlights, UnnumberedStepsFollowOnFromThePreviousStep) {
    EXPECT_EQ(highlights(u"5 | 8-10 | 4: 1 | 2"),
              (std::vector<CodeHighlight>{{1, {{5, 5}}}, {2, {{8, 10}}}, {4, {{1, 1}}}, {5, {{2, 2}}}}));
}

TEST(CodeHighlights, AllAndNone) {
    const auto parsed = highlights(u"all | none | 0: 3 | ");
    ASSERT_EQ(parsed.size(), 4u);
    EXPECT_EQ(parsed[0].step, 1);
    EXPECT_TRUE(containsLine(parsed[0].lines, 1));
    EXPECT_TRUE(containsLine(parsed[0].lines, 100000));
    EXPECT_EQ(parsed[1], (CodeHighlight{2, {}})) << "none clears";
    EXPECT_EQ(parsed[2], (CodeHighlight{0, {{3, 3}}})) << "step 0: as the slide is first shown";
    EXPECT_EQ(parsed[3], (CodeHighlight{1, {}})) << "an empty part clears too";
}

TEST(CodeHighlights, SkipsBadStepNumbers) {
    EXPECT_EQ(highlights(u"x: 3 | -1: 4 | 2: 5"), (std::vector<CodeHighlight>{{2, {{5, 5}}}}));
}

namespace {
struct State {
    int step;
    char name;
};
} // namespace

TEST(Steps, StateAtIsTheLatestStateNotAfterTheStep) {
    const std::vector<State> states{{1, 'a'}, {3, 'b'}, {3, 'c'}, {7, 'd'}};
    EXPECT_EQ(stateAt(states, 0), nullptr);
    EXPECT_EQ(stateAt(states, 1)->name, 'a');
    EXPECT_EQ(stateAt(states, 2)->name, 'a') << "held through other elements' steps";
    EXPECT_EQ(stateAt(states, 3)->name, 'c') << "the last of equal steps wins";
    EXPECT_EQ(stateAt(states, 100)->name, 'd');
}

TEST(Steps, SlideStepsInterleaveAllListings) {
    Slide slide;
    slide.code.push_back({.highlights = {{.step = 3}, {.step = 1}, {.step = 0}}});
    slide.code.push_back({.highlights = {{.step = 2}, {.step = 3}}});
    EXPECT_EQ(slide.steps(), (std::vector<int>{1, 2, 3}));
    EXPECT_TRUE(Slide{}.steps().empty());
}

TEST(CodeLayout, ShowsEveryLineWithNothingHidden) {
    const auto rows = layoutCode(4, {}, {}, {{2, 3}});
    EXPECT_EQ(lineNumbers(rows), (std::vector<int>{1, 2, 3, 4}));
    EXPECT_FALSE(rows[0].highlighted);
    EXPECT_TRUE(rows[1].highlighted);
    EXPECT_TRUE(rows[2].highlighted);
}

TEST(CodeLayout, FoldsHiddenSectionsBehindABar) {
    const auto rows = layoutCode(10, {{2, 4}, {8, 10}}, {false, false}, {});
    EXPECT_EQ(lineNumbers(rows), (std::vector<int>{1, 0, 5, 6, 7, 0}));
    EXPECT_EQ(rows[1].section, 0);
    EXPECT_EQ(rows[1].range, (LineRange{2, 4}));
    EXPECT_FALSE(rows[1].expanded);
    EXPECT_EQ(rows[5].section, 1);
}

TEST(CodeLayout, ExpandedSectionKeepsItsBarAboveItsLines) {
    const auto rows = layoutCode(5, {{2, 3}}, {true}, {});
    EXPECT_EQ(lineNumbers(rows), (std::vector<int>{1, 0, 2, 3, 4, 5}));
    EXPECT_TRUE(rows[1].expanded);
}

TEST(CodeLayout, HighlightInsideAHiddenSectionShowsIt) {
    const auto rows = layoutCode(6, {{2, 4}}, {false}, {{3, 3}});
    EXPECT_EQ(lineNumbers(rows), (std::vector<int>{1, 0, 2, 3, 4, 5, 6}));
    EXPECT_TRUE(rows[1].expanded);
    EXPECT_TRUE(rows[3].highlighted);
}
