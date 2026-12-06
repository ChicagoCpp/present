#include "present/core/BulletList.h"

#include <QDebug>
#include <QList>

namespace present::core
{
	namespace
	{
		/// The text without a leading "- ", "* " or "• " typed out of habit.
		QStringView withoutMarker(QStringView text)
		{
			for (QStringView marker : {u"- ", u"* ", u"• "})
			{
				if (text.startsWith(marker))
				{
					return text.mid(marker.size()).trimmed();
				}
			}
			return text;
		}
	} // namespace

	std::vector<Bullet> bullets(QStringView text, Transition transition, int firstStep)
	{
		std::vector<Bullet> result;
		int nextStep = firstStep;
		for (QStringView line : text.split(u'\n'))
		{
			if (line.endsWith(u'\r'))
			{
				line.chop(1);
			}
			if (line.trimmed().isEmpty())
			{
				continue;
			}

			// Indent: a tab or two spaces per level.
			int columns = 0;
			qsizetype i = 0;
			for (; i < line.size() && (line[i] == u' ' || line[i] == u'\t'); ++i)
			{
				columns += line[i] == u'\t' ? 2 : 1;
			}
			Bullet bullet{.level = columns / 2, .transition = transition};
			QStringView rest = withoutMarker(line.mid(i));

			// "[step kind]"
			int step = nextStep;
			if (rest.startsWith(u'['))
			{
				if (qsizetype const close = rest.indexOf(u']'); close > 0)
				{
					for (QStringView word : rest.mid(1, close - 1).split(u' ', Qt::SkipEmptyParts))
					{
						bool isNumber = false;
						int const number = word.toInt(&isNumber);
						if (isNumber && number >= 0)
						{
							step = number;
						}
						else if (auto const kind = transitionKind(word))
						{
							bullet.transition.kind = *kind;
						}
						else
						{
							qWarning() << "present: ignoring" << word.toString() << "in bullet" << line.toString();
						}
					}
					rest = rest.mid(close + 1).trimmed();
				}
			}

			bullet.text = withoutMarker(rest).trimmed().toString();
			bullet.step = step;
			result.push_back(bullet);
			nextStep = step + 1;
		}
		return result;
	}
} // namespace present::core
