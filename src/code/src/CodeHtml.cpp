#include "present/code/CodeHtml.h"

#include <QRegularExpression>

#include <algorithm>

namespace present::code
{
	char const* CodeTheme::colorFor(core::TokenKind kind) const
	{
		using core::TokenKind;
		switch (kind)
		{
		case TokenKind::Keyword:
			return "#cf222e";
		case TokenKind::Type:
			return "#953800";
		case TokenKind::Literal:
		case TokenKind::Number:
			return "#0550ae";
		case TokenKind::String:
			return "#0a3069";
		case TokenKind::Comment:
			return "#6e7781";
		case TokenKind::Preprocessor:
			return "#116329";
		case TokenKind::Function:
			return "#8250df";
		case TokenKind::Variable:
			return "#953800";
		}
		return text;
	}

	namespace
	{
		void appendEscaped(QString& html, QStringView text)
		{
			for (QChar const c : text)
			{
				switch (c.unicode())
				{
				case u'<':
					html += u"&lt;";
					break;
				case u'>':
					html += u"&gt;";
					break;
				case u'&':
					html += u"&amp;";
					break;
				case u'"':
					html += u"&quot;";
					break;
				case u' ':
					html += u"&nbsp;";
					break;
				default:
					html += c;
				}
			}
		}
	} // namespace

	QString toHtml(QString const& line, std::vector<core::Token> const& tokens, CodeTheme const& theme)
	{
		QString html;
		html.reserve(line.size() * 2);
		qsizetype pos = 0;
		for (core::Token const& token : tokens)
		{
			qsizetype const start = std::clamp<qsizetype>(token.start, pos, line.size());
			qsizetype const end = std::clamp<qsizetype>(token.start + token.length, start, line.size());
			appendEscaped(html, QStringView(line).mid(pos, start - pos));
			html += QStringLiteral("<span style=\"color:%1%2\">")
						.arg(QLatin1StringView(theme.colorFor(token.kind)),
							 token.kind == core::TokenKind::Comment ? QStringLiteral(";font-style:italic")
																	: QString());
			appendEscaped(html, QStringView(line).mid(start, end - start));
			html += u"</span>";
			pos = end;
		}
		appendEscaped(html, QStringView(line).mid(pos));
		return html;
	}

	QStringList splitLines(QString const& text, int tabWidth)
	{
		static QRegularExpression const lineBreak(QStringLiteral("\r\n|\r|\n"));
		QStringList lines = text.split(lineBreak);
		if (lines.size() > 1 && lines.last().isEmpty())
		{
			lines.removeLast();
		}
		tabWidth = std::max(tabWidth, 1);
		for (QString& line : lines)
		{
			if (!line.contains(u'\t'))
			{
				continue;
			}
			QString expanded;
			for (QChar const c : line)
			{
				if (c == u'\t')
				{
					expanded += QString(tabWidth - expanded.size() % tabWidth, u' ');
				}
				else
				{
					expanded += c;
				}
			}
			line = expanded;
		}
		return lines;
	}
} // namespace present::code
