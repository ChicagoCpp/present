#include "present/core/SyntaxHighlighter.h"

#include <gtest/gtest.h>

#include <utility>
#include <vector>

using namespace present::core;

namespace {

/// The highlighted pieces of each line as (text, kind), for readable expectations.
using Pieces = std::vector<std::pair<QString, TokenKind>>;

std::vector<Pieces> pieces(const QStringList& lines, const QString& language) {
    std::vector<Pieces> result;
    const auto tokens = highlight(lines, language);
    for (qsizetype i = 0; i < lines.size(); ++i) {
        Pieces line;
        for (const Token& token : tokens[size_t(i)]) {
            line.emplace_back(lines[i].mid(token.start, token.length), token.kind);
        }
        result.push_back(line);
    }
    return result;
}

Pieces piecesOf(const QString& line, const QString& language) {
    return pieces({line}, language).front();
}

} // namespace

TEST(SyntaxHighlighter, CppKeywordsTypesLiteralsAndCalls) {
    EXPECT_EQ(piecesOf("const int x = make(true);", "cpp"),
              (Pieces{{"const", TokenKind::Keyword},
                      {"int", TokenKind::Type},
                      {"make", TokenKind::Function},
                      {"true", TokenKind::Literal}}));
}

TEST(SyntaxHighlighter, CppStringsCharsAndEscapes) {
    // Plain literals: MSVC's preprocessor mishandles these raw strings inside EXPECT_EQ.
    const QString line = "auto s = \"a \\\"b\\\" c\"; char q = '\\'';";
    const Pieces expected{{"auto", TokenKind::Keyword},
                          {"\"a \\\"b\\\" c\"", TokenKind::String},
                          {"char", TokenKind::Type},
                          {"'\\''", TokenKind::String}};
    EXPECT_EQ(piecesOf(line, "cpp"), expected);
}

TEST(SyntaxHighlighter, CppNumbers) {
    EXPECT_EQ(piecesOf("f(1'000, 0x1F, 1.5e-3f, .5);", "cpp"),
              (Pieces{{"f", TokenKind::Function},
                      {"1'000", TokenKind::Number},
                      {"0x1F", TokenKind::Number},
                      {"1.5e-3f", TokenKind::Number},
                      {".5", TokenKind::Number}}));
}

TEST(SyntaxHighlighter, CppPreprocessorAndIncludes) {
    EXPECT_EQ(piecesOf("#include <vector>", "cpp"),
              (Pieces{{"#include", TokenKind::Preprocessor}, {"<vector>", TokenKind::String}}));
    EXPECT_EQ(piecesOf("  #  define N 4", "cpp"),
              (Pieces{{"#  define", TokenKind::Preprocessor}, {"4", TokenKind::Number}}));
    EXPECT_EQ(piecesOf("x = a # b;", "cpp"), (Pieces{}))
        << "# is a directive only at the start of a line";
}

TEST(SyntaxHighlighter, CppCommentsIncludingAcrossLines) {
    const auto result = pieces({"int a; // note", "/* one", "two */ int b; /* c */"}, "cpp");
    EXPECT_EQ(result[0], (Pieces{{"int", TokenKind::Type}, {"// note", TokenKind::Comment}}));
    EXPECT_EQ(result[1], (Pieces{{"/* one", TokenKind::Comment}}));
    EXPECT_EQ(result[2], (Pieces{{"two */", TokenKind::Comment},
                                 {"int", TokenKind::Type},
                                 {"/* c */", TokenKind::Comment}}));
}

TEST(SyntaxHighlighter, CppRawStringsAcrossLines) {
    const auto result = pieces({R"t(auto s = R"x(one)t", R"t(two )" still)t", R"t(three)x"; int)t"}, "cpp");
    EXPECT_EQ(result[0], (Pieces{{"auto", TokenKind::Keyword}, {R"t(R"x(one)t", TokenKind::String}}));
    EXPECT_EQ(result[1], (Pieces{{R"t(two )" still)t", TokenKind::String}}));
    EXPECT_EQ(result[2], (Pieces{{R"t(three)x")t", TokenKind::String}, {"int", TokenKind::Type}}));
}

TEST(SyntaxHighlighter, PythonTripleQuotedStringsAndPrefixes) {
    const auto result = pieces({"def f(x):", "    s = f\"{x}\"  # hi", "    '''doc", "    '''", "    return None"},
                               "python");
    EXPECT_EQ(result[0], (Pieces{{"def", TokenKind::Keyword}, {"f", TokenKind::Function}}));
    EXPECT_EQ(result[1], (Pieces{{"f\"{x}\"", TokenKind::String}, {"# hi", TokenKind::Comment}}));
    EXPECT_EQ(result[2], (Pieces{{"'''doc", TokenKind::String}}));
    EXPECT_EQ(result[3], (Pieces{{"    '''", TokenKind::String}}));
    EXPECT_EQ(result[4], (Pieces{{"return", TokenKind::Keyword}, {"None", TokenKind::Literal}}));
}

TEST(SyntaxHighlighter, CMakeCommandsVariablesAndCaseInsensitiveKeywords) {
    EXPECT_EQ(piecesOf("IF(WIN32) target_link_libraries(app PRIVATE ${LIBS}) # x", "cmake"),
              (Pieces{{"IF", TokenKind::Keyword},
                      {"target_link_libraries", TokenKind::Function},
                      {"PRIVATE", TokenKind::Type},
                      {"${LIBS}", TokenKind::Variable},
                      {"# x", TokenKind::Comment}}));
}

TEST(SyntaxHighlighter, UnknownLanguageIsPlain) {
    const auto tokens = highlight({"int x = 1;"}, "cobol");
    ASSERT_EQ(tokens.size(), 1u);
    EXPECT_TRUE(tokens[0].empty());
}

TEST(SyntaxHighlighter, LanguageFromFileNameAndAliases) {
    EXPECT_EQ(languageForFileName("widget.hpp"), "cpp");
    EXPECT_EQ(languageForFileName("/src/main.CPP"), "cpp");
    EXPECT_EQ(languageForFileName("CMakeLists.txt"), "cmake");
    EXPECT_EQ(languageForFileName("setup.py"), "python");
    EXPECT_EQ(languageForFileName("notes.txt"), "");
    EXPECT_EQ(canonicalLanguage("C++"), "cpp");
    EXPECT_EQ(canonicalLanguage("bash"), "shell");
    EXPECT_EQ(canonicalLanguage("klingon"), "");
}
