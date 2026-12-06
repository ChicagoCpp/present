#include "present/core/SourceCode.h"

#include <QDebug>

#include <limits>

namespace present::core
{
	std::vector<CodeHighlight> highlights(QStringView spec)
	{
		std::vector<CodeHighlight> result;
		int previousStep = 0;
		for (QStringView part : spec.split(u'|'))
		{
			part = part.trimmed();
			int step = previousStep + 1;
			if (qsizetype const colon = part.indexOf(u':'); colon >= 0)
			{
				bool ok = false;
				step = part.left(colon).trimmed().toInt(&ok);
				if (!ok || step < 0)
				{
					qWarning() << "present: ignoring highlight" << part.toString() << "in" << spec.toString();
					continue;
				}
				part = part.mid(colon + 1).trimmed();
			}
			CodeHighlight highlight{.step = step};
			if (part.compare(u"all", Qt::CaseInsensitive) == 0)
			{
				highlight.lines = {{1, std::numeric_limits<int>::max()}};
			}
			else if (!part.isEmpty() && part.compare(u"none", Qt::CaseInsensitive) != 0)
			{
				highlight.lines = lines(part);
			}
			result.push_back(highlight);
			previousStep = step;
		}
		return result;
	}
} // namespace present::core
