#pragma once

#include "present/core/PageRect.h"
#include "present/core/SlideTemplate.h"

#include <QString>
#include <QStringList>

#include <optional>
#include <vector>

// Chapters: runs of consecutive slides on one topic. A slide that has a
// Chapter (Slide::chapter) starts one, and the slides after it belong to it
// until the next slide that starts another. Slides before the first chapter
// belong to none.
//
// A slide whose Chapter has the same (non-empty) title as the chapter it
// follows continues that chapter rather than starting another, so every
// slide of a chapter may say which it's in. Only the first slide's Chapter
// counts: the colour and index of the others are ignored.
//
// Marking only where a chapter starts, rather than listing each chapter's
// slides, keeps chapters right as slides are added, removed and moved.
//
// The footer can show how far through its chapter the show is: a bar in the
// chapter's colour, from the left, as long as the share of the chapter's step
// positions shown so far (see ChapterProgress and Footer::progress).
//
// A chapter can also have an index (ChapterIndex): a list of its slides that
// stays on screen through the chapter, the current slide's entry highlighted,
// so the audience keeps its place in the topic.

namespace present::core
{
	/// A chapter's table of contents, kept on screen while the show is in the
	/// chapter. Its first slide is the index slide: there the list is large,
	/// the slide's content (openingBounds). On the slides after, it's a column
	/// (bounds) with the slide's own entry highlighted, and moving between
	/// them glides it from one place to the other.
	///
	/// Entries are the titles of the chapter's slides, the first excepted
	/// (it's the index itself); Slide::indexLabel gives a shorter one, or
	/// leaves a slide out. The list is drawn above the slides, so it stays
	/// still while they change under it.
	struct ChapterIndex
	{
		/// On the chapter's other slides: a column down the left, below the
		/// title. Their content should keep clear of it.
		PageRect bounds{.x = 0.025, .y = 0.31, .width = 0.19, .height = 0.58};
		/// On the chapter's first slide.
		PageRect openingBounds{.x = 0.2, .y = 0.3, .width = 0.6, .height = 0.58};
		/// Entries' text; the size is the column's.
		TextStyle style{.size = 30.0, .color = QStringLiteral("#475569")};
		/// The text size on the first slide.
		double openingSize = 52.0;
		/// Behind the current entry; empty: the chapter's colour.
		QString highlightColor;
		QString highlightTextColor = QStringLiteral("#ffffff");
		double cornerRadius = 10.0;
		/// Behind the whole list; its padding is inside the bounds.
		Backdrop panel;
		/// How long the list takes to glide between places, and the
		/// highlight between entries.
		int animationMs = 600;
		/// List the first slide too (e.g. when it's an introduction, not
		/// the index).
		bool listsOpeningSlide = false;

		friend bool operator==(ChapterIndex const&, ChapterIndex const&) = default;
	};

	struct Chapter
	{
		/// For the {chapter} placeholder; may be empty.
		QString title;
		/// The bar's colour, as QML reads colours. Empty: the deck's palette
		/// picks one by chapter number (Presentation::chapterColors()).
		QString color;
		/// The chapter's index, if it has one.
		std::optional<ChapterIndex> index;

		friend bool operator==(Chapter const&, Chapter const&) = default;
	};

	/// One line of a chapter's index.
	struct ChapterIndexEntry
	{
		int slide = 0; ///< its row in the deck
		QString label;

		friend bool operator==(ChapterIndexEntry const&, ChapterIndexEntry const&) = default;
	};

	/// A chapter's index as shown on one slide (Presentation::chapterIndexAt()).
	struct ChapterIndexState
	{
		ChapterIndex look;
		int chapterNumber = 0;
		QString color; ///< the chapter's
		/// On the chapter's first slide: the large list.
		bool opening = false;
		std::vector<ChapterIndexEntry> entries;
		/// The entry for the slide shown; -1 if it has none (the first
		/// slide, or one left out).
		int current = -1;
	};

	/// The index for QML: "bounds" and "style" (the opening ones on the
	/// first slide), "highlightColor" (the chapter's if unset),
	/// "highlightTextColor", "cornerRadius", "panel", "animationMs",
	/// "entries" (labels), "current", "opening" and "chapter" (its number).
	QVariantMap toVariant(ChapterIndexState const& state, QString const& fallbackFontFamily);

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
