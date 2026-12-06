#pragma once

#include "present/core/PageRect.h"
#include "present/core/Transition.h"

#include <QMap>
#include <QPointF>
#include <QString>
#include <QStringView>

#include <optional>
#include <vector>

// Impact lists: a list whose items land on the slide one step at a time, with
// impact, each placed, sized and turned on its own, and each drawn by an item
// template (ItemTemplate.h). Like a bulleted list, it's one list stepping in;
// unlike one, its items aren't in a column but spattered over the page.
//
// The motivating case: viewers' comments, each a card that looks like a
// comment where it was posted, slamming onto the screen with a thunk, at odd
// angles, piling up. Also: quotes, review stars, stickers, headlines, "+1"s.
//
// Items without a position are scattered over the list's area (see
// scatter()), so a list can be just the items' fields:
//
//   impacts(u"author: Dana | text: Finally, live demos that work!\n"
//           u"author: Lee  | text: The code highlights are so clear\n"
//           u"[4 pop @0.5,0.5 x1.4 r0] author: Sam | text: Ship it!")

namespace present::core
{
	/// One item of an ImpactList.
	struct ImpactItem
	{
		/// What its template shows: "{author}" in the template is
		/// fields["author"]. The short form's "text" is the unnamed field.
		QMap<QString, QString> fields;
		/// The step it lands at (see Steps.h); 0: from the slide's start.
		int step = 0;
		/// Where its centre goes, in page fractions; empty: scattered.
		std::optional<QPointF> position;
		/// Degrees clockwise; empty: scattered (see ImpactList::maxRotation).
		std::optional<double> rotation;
		/// Times its template's size.
		double scale = 1.0;
		/// How it lands; empty: its template's (ItemTemplate::transition).
		std::optional<Transition> transition;
		/// Lands this way instead, keeping the transition's timing and sound
		/// (what "[slam]" in the short form sets).
		std::optional<Transition::Kind> kind;
		/// The deck's item template to draw it with; empty: the list's.
		QString templateKey;

		friend bool operator==(ImpactItem const&, ImpactItem const&) = default;
	};

	/// Where an item ends up: centre in page fractions, and degrees clockwise.
	struct Placement
	{
		QPointF position;
		double rotation = 0.0;

		friend bool operator==(Placement const&, Placement const&) = default;
	};

	struct ImpactList
	{
		std::vector<ImpactItem> items;
		/// The deck's item template for its items (Presentation::itemTemplates()).
		QString templateKey;
		/// Where scattered items' centres go, in page fractions. Items stay
		/// whole on the page only if the area leaves room for half an item.
		PageRect area{.x = 0.2, .y = 0.32, .width = 0.6, .height = 0.52};
		/// Scattered items turn by up to this many degrees, either way.
		double maxRotation = 7.0;
		/// Every item's size, times its own scale: e.g. 0.8 for a list of many.
		double scale = 1.0;
		/// Another number scatters the items differently. The same number
		/// always gives the same places, in the editor and the show.
		quint32 seed = 1;

		friend bool operator==(ImpactList const&, ImpactList const&) = default;
	};

	/// Places for `count` items, spread over `area` so that items next to each
	/// other in the list land apart: a grid of about one cell per item, cells
	/// shaped like the items (`itemAspect`, width over height in page pixels,
	/// so wide cards get fewer columns and more rows), taken in a shuffled
	/// order, each item somewhere in its cell, turned by up to `maxRotation`
	/// either way. Deterministic for a given `seed`.
	std::vector<Placement> scatter(
		int count, PageRect const& area, double maxRotation, quint32 seed, double itemAspect = 1.0);

	/// Where each of the list's items goes: its own position and rotation,
	/// else its scattered one (for items `itemAspect` wide, as above).
	std::vector<Placement> placements(ImpactList const& list, double itemAspect = 1.0);

	/// Items from a short form, one per line (blank lines skipped). A line is
	/// fields separated by "|", each "name: value", except one without a name,
	/// which is "text". "\|" is a "|" in a value. Each item lands at the step
	/// after the one before (the first at `firstStep`) unless the line starts
	/// with brackets that say otherwise; they hold any of
	///
	///   3          the step (0: shown from the start)
	///   slam       the transition (transitionKindName()), the template's
	///              duration and sound kept
	///   @0.3,0.4   where its centre goes, in page fractions
	///   r-6        its rotation, in degrees clockwise
	///   x1.5       its scale
	///
	/// e.g. "[2 slam @0.3,0.4 r-6 x1.2] author: Dana | Finally, live demos!"
	/// A field starts with one word (letters, digits, "_" or "-") then ": ".
	/// So text that starts "Note: ..." would be a field named "Note": write
	/// "text: Note: ..." for that.
	std::vector<ImpactItem> impacts(QStringView text, int firstStep = 1);
} // namespace present::core
