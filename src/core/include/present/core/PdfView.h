#pragma once

#include "present/core/PageRect.h"
#include "present/core/Transition.h"

#include <QString>
#include <QStringView>
#include <QUrl>
#include <QVariantMap>

#include <vector>

// A PDF on a slide: a page of a document, or part of one, in a box, moving
// to other pages and other parts of a page as the presenter steps, e.g.
// through a paper's motivation, its wording and its poll results.
//
// What it shows at each step comes from a short form, one part per step,
// separated by '|':
//
//   pdfPages(u"1 | 3 top | 3 @.55 | 7 0,.2,.5,.3")
//
// A part is `[step:] page [where]`. Pages count from 1. `where` is
//   (nothing)  the whole page, fitted into the box
//   top        the page's full width, from its top (as a reader scrolls)
//   bottom     the full width, scrolled to the bottom
//   @y         the full width, from `y` (a fraction) down the page: @.5 is halfway
//   x,y,w,h    that region of the page (fractions of it), fitted whole
// A part without a step number comes at the previous one's step + 1; the
// first comes at step 0, the slide as first shown. As everywhere, a step
// shows the latest part at or before it ("hold last state", Steps.h).
//
// The document can be a local file or an http(s) URL; the app downloads a
// URL once and keeps the copy (code::DownloadCache), so a deck shown again
// offline still has it.

namespace present::core
{
	/// What a PDF view shows from one step on.
	struct PdfPage
	{
		int step = 0;
		int page = 1; ///< from 1
		/// The part of the page shown, in fractions of the page. With fitWidth,
		/// only x, width and y count: the view is as wide as the region and
		/// starts at y, clamped so it doesn't run past the page's bottom.
		PageRect region{};
		bool fitWidth = false;

		friend bool operator==(PdfPage const&, PdfPage const&) = default;
	};

	/// The parts of a PDF shown at each step, from the short form above.
	/// Parts that don't parse are warned about and skipped.
	std::vector<PdfPage> pdfPages(QStringView spec);

	struct PdfView
	{
		/// Under the title, above the footer, most of the page's width.
		static constexpr PageRect kDefaultBounds{.x = 0.0625, .y = 0.26, .width = 0.875, .height = 0.64};

		/// A local file (QUrl::fromLocalFile) or an http(s) URL.
		QUrl source;
		PageRect bounds = kDefaultBounds;
		/// What shows at each step (pdfPages()); empty: the first page, whole.
		std::vector<PdfPage> pages;
		/// How another page comes in on a step forward: fade, left, right,
		/// top, bottom or pop (others fade); none cuts. Moving within one page
		/// pans and zooms over the same time. Going back, or arriving, cuts.
		Transition change{.kind = Transition::Kind::Fade, .durationMs = 600};
		/// A caption bar above the page: the document's name and the page.
		bool showCaption = true;
		/// The caption's name; empty: the paper number (paperNumber()), else
		/// the document's own title, else its file name.
		QString caption;

		friend bool operator==(PdfView const&, PdfView const&) = default;
	};

	/// What `view` shows at `step`: the latest of its pages at or before it,
	/// else the first page, whole.
	PdfPage pdfPageAt(PdfView const& view, int step);

	/// The C++ committee (WG21) paper number in a document's file name, e.g.
	/// "P2971R3" for .../papers/2025/p2971r3.pdf (also N-numbered papers);
	/// empty if it isn't one.
	QString paperNumber(QUrl const& source);

	/// For QML: source (as a string), bounds, page (from 1), region (a rect
	/// in fractions of the page), fitWidth, transition, showCaption, caption
	/// (empty: QML uses the document's title), paper, fileName and address.
	QVariantMap toVariant(PdfView const& view, int step);
} // namespace present::core
