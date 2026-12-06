#pragma once

#include <QString>
#include <QStringList>

#include <vector>

// A small, rule-based syntax highlighter for code on slides. It recognises
// comments, strings, numbers, keywords, types, literals, preprocessor lines,
// function calls and variables: enough to read code at a glance, without
// pulling in a full highlighting engine.
//
// Languages: "cpp" (also C), "c", "cmake", "python", "json", "shell",
// "javascript", "qml". Anything else is shown unhighlighted.

namespace present::core
{
	enum class TokenKind
	{
		Keyword,
		Type,
		Literal, ///< true, false, nullptr, None, ...
		String,
		Number,
		Comment,
		Preprocessor,
		Function, ///< a name being called or defined: name(...)
		Variable, ///< ${CMAKE_VAR}, $SHELL_VAR
	};

	/// A highlighted span of one line, in characters. Text between tokens is plain.
	struct Token
	{
		int start = 0;
		int length = 0;
		TokenKind kind = TokenKind::Keyword;

		friend bool operator==(Token const&, Token const&) = default;
	};

	/// The language for a file name ("widget.hpp" -> "cpp",
	/// "CMakeLists.txt" -> "cmake"), or empty when unknown.
	QString languageForFileName(QString const& fileName);

	/// `language` as one of the names above: lower-cased, with aliases such as
	/// "c++", "py", "bash", "js" mapped. Empty when unknown.
	QString canonicalLanguage(QString const& language);

	/// Tokens for each of `lines`, in order. Comments and strings that span
	/// lines (C++ block comments and raw strings, Python triple-quoted strings)
	/// carry over. An unknown language gives no tokens.
	std::vector<std::vector<Token>> highlight(QStringList const& lines, QString const& language);
} // namespace present::core
