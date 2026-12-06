#include "present/core/LineRange.h"

#include <QDebug>
#include <QString>

#include <algorithm>

namespace present::core
{
	std::vector<LineRange> lines(QStringView spec)
	{
		std::vector<LineRange> result;
		for (QStringView part : spec.split(u','))
		{
			part = part.trimmed();
			if (part.isEmpty())
			{
				continue;
			}
			qsizetype const dash = part.indexOf(u'-');
			bool okFirst = false;
			bool okLast = false;
			int first = 0;
			int last = 0;
			if (dash < 0)
			{
				first = last = part.toInt(&okFirst);
				okLast = okFirst;
			}
			else
			{
				first = part.left(dash).trimmed().toInt(&okFirst);
				last = part.mid(dash + 1).trimmed().toInt(&okLast);
			}
			if (!okFirst || !okLast || first < 1 || last < 1)
			{
				qWarning() << "present: ignoring line range" << part.toString() << "in"
						   << spec.toString();
				continue;
			}
			result.push_back({std::min(first, last), std::max(first, last)});
		}
		return result;
	}

	std::vector<LineRange> normalized(std::vector<LineRange> ranges, int lineCount)
	{
		std::vector<LineRange> clamped;
		for (LineRange range : ranges)
		{
			if (range.first > range.last)
			{
				std::swap(range.first, range.last);
			}
			range.first = std::max(range.first, 1);
			range.last = std::min(range.last, lineCount);
			if (range.first <= range.last)
			{
				clamped.push_back(range);
			}
		}
		std::sort(
			clamped.begin(), clamped.end(),
			[](LineRange const& a, LineRange const& b) { return a.first < b.first; });

		std::vector<LineRange> merged;
		for (LineRange const& range : clamped)
		{
			if (!merged.empty() && range.first <= merged.back().last + 1)
			{
				merged.back().last = std::max(merged.back().last, range.last);
			}
			else
			{
				merged.push_back(range);
			}
		}
		return merged;
	}

	bool containsLine(std::vector<LineRange> const& ranges, int line)
	{
		return std::any_of(
			ranges.begin(), ranges.end(), [line](LineRange const& r) { return r.contains(line); });
	}
} // namespace present::core
