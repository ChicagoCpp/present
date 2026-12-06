#pragma once

#include <QString>
#include <QStringList>

// Chapters: runs of consecutive slides on one topic. A slide that has a
// Chapter (Slide::chapter) starts one, and the slides after it belong to it
// until the next slide that starts another. Slides before the first chapter
// belong to none.
//
// Marking only where a chapter starts, rather than listing each chapter's
// slides, keeps chapters right as slides are added, removed and moved.
//
// The footer can show how far through its chapter the show is: a bar in the
// chapter's colour, from the left, as long as the share of the chapter's step
// positions shown so far (see ChapterProgress and Footer::progress).

namespace present::core
{
	struct Chapter
	{
		/// For the {chapter} placeholder; may be empty.
		QString title;
		/// The bar's colour, as QML reads colours. Empty: the deck's palette
		/// picks one by chapter number (Presentation::chapterColors()).
		QString color;

		friend bool operator==(Chapter const&, Chapter const&) = default;
	};

	/// Distinct colours that read on light and dark slides: blue, amber,
	/// emerald, rose, violet, cyan, orange, lime. Chapter n gets the n'th,
	/// round again after the last.
	QStringList defaultChapterColors();

	/// Where the show is in its chapter (Presentation::chapterAt()).
	///
	/// Progress counts step positions, not slides: a slide with three steps
	/// is four positions (as first shown, then after each step), so each
	/// "next" moves the bar on, and a slide full of steps weighs more than a
	/// slide with none.
	struct ChapterProgress
	{
		int number = 0; ///< from 1
		int count = 0;	///< chapters in the deck
		QString title;
		QString color; ///< its own, else from the palette
		int firstSlide = 0;
		int lastSlide = 0;
		/// Positions shown so far, this one included (1 at the chapter's
		/// first slide as first shown), out of `positions`.
		int position = 0;
		int positions = 0;

		/// position / positions: just above 0 at the start, 1 at the last
		/// step of the last slide.
		double fraction() const
		{
			return positions > 0 ? double(position) / double(positions) : 0.0;
		}

		friend bool operator==(ChapterProgress const&, ChapterProgress const&) = default;
	};
} // namespace present::core
