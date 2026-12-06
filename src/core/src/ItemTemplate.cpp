#include "present/core/ItemTemplate.h"

#include <QFileInfo>

namespace present::core
{
	namespace
	{
		bool isNameCharacter(QChar c)
		{
			return c.isLetterOrNumber() || c == u'_' || c == u'-';
		}

		/// A picture location that names a field: the field's value as a URL.
		/// A plain path (relative paths from the working folder) becomes a file URL.
		QUrl expandLocation(QUrl const& location, QMap<QString, QString> const& fields,
							QMap<QString, QString> const& defaults)
		{
			// QUrl keeps braces percent-encoded ("%7Bavatar%7D") even when
			// asked for the URL fully decoded.
			QString const written = QUrl::fromPercentEncoding(location.toString().toUtf8());
			if (!written.contains(u'{'))
			{
				return location;
			}
			QString const value = expandFields(written, fields, defaults).trimmed();
			if (value.isEmpty())
			{
				return {};
			}
			QUrl const url(value);
			// "C:/x.png" parses with "c" as its scheme; a real scheme is longer.
			if (url.scheme().size() > 1)
			{
				return url;
			}
			return QUrl::fromLocalFile(QFileInfo(value).absoluteFilePath());
		}
	} // namespace

	QString expandFields(QString const& text, QMap<QString, QString> const& fields,
						 QMap<QString, QString> const& defaults)
	{
		if (!text.contains(u'{'))
		{
			return text;
		}
		QString result;
		result.reserve(text.size());
		qsizetype i = 0;
		while (i < text.size())
		{
			qsizetype const open = text.indexOf(u'{', i);
			if (open < 0)
			{
				result += QStringView(text).mid(i);
				break;
			}
			result += QStringView(text).mid(i, open - i);
			qsizetype close = open + 1;
			while (close < text.size() && isNameCharacter(text[close]))
			{
				++close;
			}
			qsizetype const nameEnd = close;
			// "{name:2}": its first 2 characters.
			qsizetype length = -1;
			if (close < text.size() && text[close] == u':')
			{
				qsizetype digitsEnd = close + 1;
				while (digitsEnd < text.size() && text[digitsEnd].isDigit())
				{
					++digitsEnd;
				}
				if (digitsEnd > close + 1)
				{
					length = text.mid(close + 1, digitsEnd - close - 1).toInt();
					close = digitsEnd;
				}
			}
			if (close < text.size() && text[close] == u'}' && nameEnd > open + 1)
			{
				QString const name = text.mid(open + 1, nameEnd - open - 1);
				QString const value = fields.contains(name) ? fields.value(name) : defaults.value(name);
				result += length >= 0 ? value.trimmed().left(length) : value;
				i = close + 1;
			}
			else
			{
				result += u'{'; // not a field: keep it
				i = open + 1;
			}
		}
		return result;
	}

	Decoration withFields(Decoration part, QMap<QString, QString> const& fields,
						  QMap<QString, QString> const& defaults)
	{
		auto const expand = [&](QString& text) { text = expandFields(text, fields, defaults); };
		auto const expandStyle = [&](TextStyle& style)
		{
			expand(style.color);
			expand(style.backdrop.color);
			expand(style.backdrop.borderColor);
		};
		if (auto* label = std::get_if<Label>(&part))
		{
			expand(label->text);
			expandStyle(label->style);
		}
		else if (auto* shape = std::get_if<Shape>(&part))
		{
			expand(shape->fill);
			expand(shape->stroke);
		}
		else if (auto* picture = std::get_if<Picture>(&part))
		{
			picture->location = expandLocation(picture->location, fields, defaults);
		}
		return part;
	}

	QVariantMap toVariant(ItemTemplate const& itemTemplate, QMap<QString, QString> const& fields,
						  Branding const& branding)
	{
		std::vector<Decoration> parts;
		parts.reserve(itemTemplate.parts.size());
		for (Decoration const& part : itemTemplate.parts)
		{
			parts.push_back(withFields(part, fields, itemTemplate.defaults));
		}
		Shadow const& shadow = itemTemplate.shadow;
		return {
			{QStringLiteral("width"), itemTemplate.width},
			{QStringLiteral("height"), itemTemplate.height},
			{QStringLiteral("background"), itemTemplate.background},
			{QStringLiteral("borderColor"), itemTemplate.borderColor},
			{QStringLiteral("borderWidth"), itemTemplate.borderWidth},
			{QStringLiteral("cornerRadius"), itemTemplate.cornerRadius},
			{QStringLiteral("fontFamily"), itemTemplate.fontFamily},
			{QStringLiteral("shadow"),
			 QVariantMap{
				 {QStringLiteral("color"), shadow.color},
				 {QStringLiteral("opacity"), shadow.opacity},
				 {QStringLiteral("offsetX"), shadow.offsetX},
				 {QStringLiteral("offsetY"), shadow.offsetY},
				 {QStringLiteral("blur"), shadow.blur},
			 }},
			{QStringLiteral("parts"), toVariant(parts, itemTemplate.fontFamily, branding)},
		};
	}
} // namespace present::core
