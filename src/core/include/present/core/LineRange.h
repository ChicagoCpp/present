#pragma once

#include <QStringView>

#include <vector>

namespace present::core
{
	/// Lines `first` to `last` (inclusive) of a source text, numbered from 1 as an
	/// editor numbers them.
	struct LineRange
	{
		int first = 1;
		int last = 1;

		bool contains(int line) const { return line >= first && line <= last; }
		bool intersects(LineRange const& other) const
		{
			return first <= other.last && other.first <= last;
		}

		friend bool operator==(LineRange const&, LineRange const&) = default;
	};

	/// Parses a list of lines such as "3-5, 8, 10-12" (any order; a reversed
	/// range like "5-3" is turned around). Parts that aren't a number or a range
	/// are skipped with a warning.
	std::vector<LineRange> lines(QStringView spec);

	/// `ranges` clamped to lines 1..lineCount, sorted, with overlapping or
	/// adjacent ranges merged. Ranges wholly outside the text are dropped.
	std::vector<LineRange> normalized(std::vector<LineRange> ranges, int lineCount);

	/// Whether any of `ranges` contains `line`.
	bool containsLine(std::vector<LineRange> const& ranges, int line);
} // namespace present::core
