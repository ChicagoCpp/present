#include "present/core/Markup.h"

namespace present::core
{
	namespace
	{
		/// Where the piece of markup at `i` ends: past a tag (<...>) or an
		/// entity (&...;), or one character on. `visible` says if it shows.
		qsizetype pieceEnd(QStringView markup, qsizetype i, bool& visible)
		{
			QChar const c = markup[i];
			if (c == u'<')
			{
				qsizetype const close = markup.indexOf(u'>', i);
				if (close >= 0)
				{
					visible = false;
					return close + 1;
				}
			}
			else if (c == u'&')
			{
				qsizetype const semicolon = markup.indexOf(u';', i);
				// An entity is short and has no spaces: "&amp;", "&#8226;".
				if (semicolon > i + 1 && semicolon - i <= 10 && !markup.mid(i, semicolon - i).contains(u' '))
				{
					visible = true;
					return semicolon + 1;
				}
			}
			visible = true;
			return i + 1;
		}
	} // namespace

	int visibleLength(QStringView markup)
	{
		int count = 0;
		for (qsizetype i = 0; i < markup.size();)
		{
			bool visible = false;
			i = pieceEnd(markup, i, visible);
			count += visible ? 1 : 0;
		}
		return count;
	}

	QString visiblePrefix(QStringView markup, int count)
	{
		qsizetype i = 0;
		int shown = 0;
		while (i < markup.size())
		{
			bool visible = false;
			qsizetype const end = pieceEnd(markup, i, visible);
			if (visible && shown == count)
			{
				break;
			}
			shown += visible ? 1 : 0;
			i = end;
		}
		return markup.left(i).toString();
	}
} // namespace present::core
