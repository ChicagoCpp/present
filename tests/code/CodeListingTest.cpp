#include "present/code/CodeHtml.h"
#include "present/code/CodeListingModel.h"
#include "present/code/CodeLoader.h"
#include "present/core/Presentation.h"
#include "present/core/SlideNavigator.h"

#include "TestHelpers.h"

#include <QFile>
#include <QTemporaryDir>
#include <QVariantMap>

#include <gtest/gtest.h>

using namespace present;

TEST(CodeHtml, EscapesMarkupAndKeepsSpaces) {
    EXPECT_EQ(code::toHtml("a <b> & \"c\"", {}), "a&nbsp;&lt;b&gt;&nbsp;&amp;&nbsp;&quot;c&quot;");
}

TEST(CodeHtml, ColoursTokens) {
    const QString html = code::toHtml("int x; // y", {{0, 3, core::TokenKind::Type}, {7, 4, core::TokenKind::Comment}});
    EXPECT_EQ(html, QStringLiteral("<span style=\"color:#953800\">int</span>&nbsp;x;&nbsp;"
                                   "<span style=\"color:#6e7781;font-style:italic\">//&nbsp;y</span>"));
}

TEST(CodeHtml, SplitsLinesAndExpandsTabsToTabStops) {
    EXPECT_EQ(code::splitLines("a\r\nb\rc\n", 4), (QStringList{"a", "b", "c"}));
    EXPECT_EQ(code::splitLines("\tx\n12\ty", 4), (QStringList{"    x", "12  y"}));
    EXPECT_EQ(code::splitLines("one", 4), QStringList{"one"});
}

TEST(CodeLoader, ReadsLocalFilesAndNoticesEdits) {
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = dir.filePath("example.cpp");
    {
        QFile file(path);
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        file.write("int one;\n");
    }
    code::CodeLoader loader;
    const QUrl url = QUrl::fromLocalFile(path);
    EXPECT_EQ(loader.get(url).text, "int one;\n");

    QUrl changed;
    QObject::connect(&loader, &code::CodeLoader::changed, [&](const QUrl& u) { changed = u; });
    {
        QFile file(path);
        ASSERT_TRUE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write("int two;\n");
    }
    ASSERT_TRUE(test::waitFor([&] { return changed == url; }));
    EXPECT_EQ(loader.get(url).text, "int two;\n");
}

TEST(CodeLoader, ReportsMissingFiles) {
    code::CodeLoader loader;
    const auto result = loader.get(QUrl::fromLocalFile("/no/such/dir/file.cpp"));
    EXPECT_TRUE(result.text.isEmpty());
    EXPECT_FALSE(result.error.isEmpty());
}

namespace {

/// A deck whose first slide has one listing of `text`, and a second plain slide.
class CodeListingModelTest : public ::testing::Test {
protected:
    void SetUp() override {
        core::Slide first;
        first.code.push_back({
            .text = "line 1\nline 2\nline 3\nline 4\nline 5\nline 6\n",
            .fileName = "notes.txt",
            .highlights = {{.step = 1, .lines = {{2, 2}}}, {.step = 2, .lines = {{5, 5}}}},
            .hidden = {{3, 4}},
        });
        deck.appendSlide(first);
        deck.appendSlide({});
        model.setNavigator(&nav);
    }

    /// Each row as a line number, or 0 for a section bar.
    std::vector<int> rows() const {
        std::vector<int> result;
        for (const QVariant& row : model.rows()) {
            const QVariantMap map = row.toMap();
            result.push_back(map["kind"] == "line" ? map["number"].toInt() : 0);
        }
        return result;
    }

    bool highlighted(int line) const {
        for (const QVariant& row : model.rows()) {
            const QVariantMap map = row.toMap();
            if (map["kind"] == "line" && map["number"].toInt() == line) {
                return map["highlighted"].toBool();
            }
        }
        return false;
    }

    core::Presentation deck;
    core::SlideNavigator nav{&deck};
    code::CodeListingModel model;
};

} // namespace

TEST_F(CodeListingModelTest, ShowsTheListingWithHiddenLinesFolded) {
    EXPECT_TRUE(model.exists());
    EXPECT_EQ(model.fileName(), "notes.txt");
    EXPECT_EQ(model.status(), "");
    EXPECT_EQ(rows(), (std::vector<int>{1, 2, 0, 5, 6}));
    EXPECT_EQ(model.columns(), 6);
    EXPECT_EQ(model.lineNumberDigits(), 1);
    EXPECT_FALSE(highlighted(2));
}

TEST_F(CodeListingModelTest, HighlightsFollowTheSteps) {
    nav.next();
    EXPECT_TRUE(highlighted(2));
    nav.next();
    EXPECT_FALSE(highlighted(2));
    EXPECT_TRUE(highlighted(5));
    nav.next();
    EXPECT_EQ(nav.currentIndex(), 1);
    EXPECT_FALSE(model.exists()) << "the second slide has no listing";
}

TEST_F(CodeListingModelTest, ReportsTheHighlightedRowsAndWhenTheyMove) {
    EXPECT_EQ(model.highlightFirstRow(), -1);
    int moves = 0;
    QObject::connect(&model, &code::CodeListingModel::highlightMoved, [&] { ++moves; });
    nav.next();
    EXPECT_EQ(model.highlightFirstRow(), 1); // rows: 1, 2, bar, 5, 6
    EXPECT_EQ(model.highlightLastRow(), 1);
    EXPECT_EQ(moves, 1);
    model.toggleSection(0); // rows change, the highlighted lines don't
    EXPECT_EQ(moves, 1);
    nav.next();
    EXPECT_EQ(model.highlightFirstRow(), 3); // rows: 1, 2, bar, 5, 6 (folded again)
    EXPECT_EQ(moves, 2);
}

TEST_F(CodeListingModelTest, OpenedSectionsCloseOnAnyNavigation) {
    model.toggleSection(0);
    EXPECT_EQ(rows(), (std::vector<int>{1, 2, 0, 3, 4, 5, 6}));
    nav.next(); // a step, not a slide change
    EXPECT_EQ(rows(), (std::vector<int>{1, 2, 0, 5, 6}));

    model.setAllExpanded(true);
    EXPECT_TRUE(model.allExpanded());
    nav.previous();
    EXPECT_FALSE(model.allExpanded());
}

TEST_F(CodeListingModelTest, OptionsChangeTheSlideButKeepOpenedSections) {
    model.toggleSection(0);
    model.setShowLineNumbers(false);
    EXPECT_FALSE(deck.slide(0).code[0].showLineNumbers);
    EXPECT_FALSE(model.showLineNumbers());
    EXPECT_EQ(rows(), (std::vector<int>{1, 2, 0, 3, 4, 5, 6})) << "an edit isn't navigation";
}

TEST_F(CodeListingModelTest, LoadsFromALocationThroughTheLoader) {
    QTemporaryDir dir;
    const QString path = dir.filePath("widget.h");
    {
        QFile file(path);
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        file.write("#pragma once\nstruct Widget {};\n");
    }
    core::Slide slide;
    slide.code.push_back({.location = QUrl::fromLocalFile(path)});
    deck.setSlide(0, slide);
    code::CodeLoader loader;
    model.setLoader(&loader);

    EXPECT_EQ(model.fileName(), "widget.h");
    EXPECT_EQ(model.language(), "cpp");
    EXPECT_EQ(rows(), (std::vector<int>{1, 2}));
    EXPECT_TRUE(model.rows()[0].toMap()["html"].toString().contains("#pragma"));
}
