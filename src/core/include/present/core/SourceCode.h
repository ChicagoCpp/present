#pragma once

#include "present/core/LineRange.h"
#include "present/core/PageRect.h"

#include <QString>
#include <QStringView>
#include <QUrl>

#include <vector>

namespace present::core
{
	/// Lines to highlight from a step on (see Steps.h). An empty `lines`
	/// clears the highlight.
	struct CodeHighlight
	{
		int step = 0; ///< 0: from when the slide is first shown
		std::vector<LineRange> lines;

		friend bool operator==(CodeHighlight const&, CodeHighlight const&) = default;
	};

	/// Highlights from a short spec: steps separated by "|", each "step: lines".
	///
	///   "1: 23-24 | 3: 27-34"    lines 23-24 at step 1, lines 27-34 at step 3
	///   "5 | 8-10 | all | none"  steps 1, 2, 3, 4: a step without a number is
	///                            the one after the previous step (1 for the first)
	///
	/// Lines are as for lines(); "all" highlights every line, and "none" (or
	/// nothing) clears the highlight. Parts that don't parse are skipped with a
	/// warning.
	std::vector<CodeHighlight> highlights(QStringView spec);

	/// A source code listing on a slide: syntax highlighted, sized to fit, with
	/// optional line numbers and file name, lines that can be folded away, and
	/// highlights that step through the code.
	///
	/// Line numbers everywhere here (hidden, highlights) are the source's own,
	/// counted from 1, as an editor shows them.
	struct SourceCode
	{
		/// Default placement: under the title, full width.
		static constexpr PageRect kDefaultBounds{.x = 0.0625, .y = 0.25, .width = 0.875, .height = 0.68};

		/// Where the code comes from: a local file or an http(s) URL. Ignored
		/// when `text` is set.
		QUrl location;
		/// The code itself, instead of a location.
		QString text;
		/// Name shown above the code. Default: the file name from `location`.
		/// Useful with `text`, e.g. "widget.h" beside "widget.cpp".
		QString fileName;
		/// Language for highlighting ("cpp", "cmake", "python", ...); empty
		/// means guess from the file name. See languageForFileName().
		QString language;
		PageRect bounds = kDefaultBounds;
		/// Highlights by step; see Steps.h for how steps work.
		std::vector<CodeHighlight> highlights;
		/// Lines folded behind a thin bar that can be clicked open.
		std::vector<LineRange> hidden;
		bool showLineNumbers = true;
		bool showFileName = true;
		/// Monospace font family; empty uses the system's fixed-width font.
		QString fontFamily;
		/// Largest font size, in page pixels (the page is 1080 high). Smaller
		/// sizes are used when needed to fit the code in `bounds`.
		double maxFontSize = 40.0;
		/// Smallest font size, in page pixels. Code that doesn't fit at this
		/// size scrolls, and each step scrolls its highlight into view.
		double minFontSize = 18.0;
		int tabWidth = 4;

		/// The name to show: fileName, else the file name of `location`.
		QString displayName() const
		{
			return !fileName.isEmpty() ? fileName : location.fileName();
		}

		friend bool operator==(SourceCode const&, SourceCode const&) = default;
	};
} // namespace present::core
