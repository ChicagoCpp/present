#include "present/core/CodeLayout.h"

#include <algorithm>

namespace present::core
{
	std::vector<CodeRow> layoutCode(
		int lineCount, std::vector<LineRange> const& sections, std::vector<bool> const& expanded,
		std::vector<LineRange> const& highlighted)
	{
		std::vector<CodeRow> rows;
		auto addLine = [&](int line)
		{
			rows.push_back(
				{.kind = CodeRow::Kind::Line,
				 .line = line,
				 .highlighted = containsLine(highlighted, line)});
		};

		int line = 1;
		for (size_t i = 0; i < sections.size(); ++i)
		{
			LineRange const& section = sections[i];
			for (; line < section.first && line <= lineCount; ++line)
			{
				addLine(line);
			}
			bool const holdsHighlight = std::any_of(
				highlighted.begin(), highlighted.end(),
				[&](LineRange const& h) { return h.intersects(section); });
			bool const shown = (i < expanded.size() && expanded[i]) || holdsHighlight;
			rows.push_back(
				{.kind = CodeRow::Kind::SectionBar,
				 .section = int(i),
				 .range = section,
				 .expanded = shown});
			if (shown)
			{
				for (int hiddenLine = section.first; hiddenLine <= section.last; ++hiddenLine)
				{
					addLine(hiddenLine);
				}
			}
			line = section.last + 1;
		}
		for (; line <= lineCount; ++line)
		{
			addLine(line);
		}
		return rows;
	}
} // namespace present::core
