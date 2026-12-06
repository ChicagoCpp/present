#pragma once

#include "present/core/SyntaxHighlighter.h"

#include <QString>

#include <vector>

namespace present::code
{
	/// Colours for code listings: a light theme that reads well on projectors.
	struct CodeTheme
	{
		char const* background = "#f6f8fa";
		char const* text = "#24292f";
		char const* lineNumber = "#8c959f";
		char const* highlight = "#fff1b8";		 ///< behind highlighted lines
		char const* highlightAccent = "#d4a72c"; ///< bar at the left of highlighted lines
		char const* sectionBar = "#d0d7de";
		char const* header = "#eaeef2";

		char const* colorFor(core::TokenKind kind) const;
	};

	inline constexpr CodeTheme kLightTheme{};

	/// `line` as rich text for a QML Text: tokens coloured, markup characters
	/// escaped, and spaces made non-breaking so indentation survives.
	QString toHtml(
		QString const& line, std::vector<core::Token> const& tokens,
		CodeTheme const& theme = kLightTheme);

	/// `text` split into lines (any of \n, \r\n, \r), with tabs expanded to
	/// `tabWidth` columns. A final line break doesn't add an empty last line.
	QStringList splitLines(QString const& text, int tabWidth);
} // namespace present::code
