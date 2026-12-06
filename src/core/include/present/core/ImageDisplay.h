#pragma once

#include "present/core/BulletList.h"
#include "present/core/PageRect.h"
#include "present/core/SlideTemplate.h"
#include "present/core/Transition.h"

#include <QUrl>

#include <optional>
#include <vector>

// An image display: a box on a slide that shows the picture of the bullet
// most recently revealed, so the visuals change as the bullets come in.
//
// A bullet names its picture in the short form (BulletList.h):
//
//   [left] Frequent slide duplication | image: duplication.svg
//
// and the display follows the steps: at each step it shows the picture of
// the latest bullet shown by then that has one ("hold last state", as
// Steps.h). A bullet without a picture leaves the one before up. Before any
// bullet with a picture, it shows its own `image`, if any.

namespace present::core
{
	struct ImageDisplay
	{
		/// Default placement: the right of the page, beside a bulleted list
		/// that has been narrowed to the left (see kBulletsBeside).
		static constexpr PageRect kDefaultBounds{.x = 0.54, .y = 0.3, .width = 0.41, .height = 0.58};
		/// A bulleted list's bounds that leave room for a display at kDefaultBounds.
		static constexpr PageRect kBulletsBeside{.x = 0.0625, .y = 0.33, .width = 0.45, .height = 0.56};

		PageRect bounds = kDefaultBounds;
		ImageFit fit = ImageFit::Contain;
		/// Shown before any bullet with a picture has come in; empty: nothing.
		QUrl image;
		/// The bulleted list (an index into Slide::bullets) whose pictures it
		/// shows; none: every list on the slide.
		std::optional<int> list;
		/// Where pictures named by a relative path are, e.g.
		/// QUrl::fromLocalFile("C:/talk/pictures/") (keep the trailing slash).
		/// Empty: relative paths are left as they are.
		QUrl folder;
		/// How a new picture replaces the one before when the presenter steps
		/// forward: fade (a cross-fade), left/right/top/bottom (slides in over
		/// it, from that side of the box), pop, or none (cuts). Others fade.
		/// Going back, or arriving at the slide, cuts.
		Transition change{.kind = Transition::Kind::Fade, .durationMs = 450};
		/// Behind the picture, e.g. a white card; its padding is kept inside.
		Panel panel;

		friend bool operator==(ImageDisplay const&, ImageDisplay const&) = default;
	};

	/// The picture `display` shows at `step` (the author's step number; 0 is
	/// the slide as first shown), from the pictures of `lists`' bullets.
	/// Relative pictures are resolved against display.folder.
	QUrl imageAt(ImageDisplay const& display, std::vector<BulletList> const& lists, int step);

	/// For QML: bounds (page fractions), fit ("contain", ...), image (the URL
	/// at `step`, as a string; empty for none), transition (toVariant(change)),
	/// panel (as a Backdrop's map).
	QVariantMap toVariant(ImageDisplay const& display, std::vector<BulletList> const& lists, int step);
} // namespace present::core
