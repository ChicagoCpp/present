#pragma once

#include "present/core/LineRange.h"

#include <vector>

namespace present::core
{
	/// One row of a code listing as drawn: a source line, or the thin bar that
	/// stands for a hidden section.
	struct CodeRow
	{
		enum class Kind
		{
			Line,
			SectionBar,
		};
		Kind kind = Kind::Line;
		int line = 0;		   ///< Line: the source line number (from 1)
		int section = -1;	   ///< SectionBar: index into the normalized hidden sections
		LineRange range{};	   ///< SectionBar: the lines it hides
		bool expanded = false; ///< SectionBar: its lines are shown below it
		bool highlighted = false; ///< Line: part of the current highlight

		friend bool operator==(CodeRow const&, CodeRow const&) = default;
	};

	/// The rows for a listing of `lineCount` lines.
	///
	/// `sections` are the hidden sections, as normalized() returns them. Each
	/// gets a bar row; its lines follow the bar only if `expanded[section]` is
	/// set, or if it contains a highlighted line (a highlight inside a hidden
	/// section shows it, so stepping through code never highlights nothing).
	/// A bar stays when its section is shown, so it can be clicked to hide it.
	std::vector<CodeRow> layoutCode(
		int lineCount, std::vector<LineRange> const& sections, std::vector<bool> const& expanded,
		std::vector<LineRange> const& highlighted);
} // namespace present::core
