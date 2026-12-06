#pragma once

#include "present/core/PageRect.h"
#include "present/core/SlideTemplate.h"
#include "present/core/Transition.h"

#include <QString>
#include <QStringList>
#include <QStringView>
#include <QUrl>

#include <optional>
#include <vector>

namespace present::core
{
	/// One bullet of a BulletList.
	struct Bullet
	{
		/// The text, with optional HTML markup to override the list's style
		/// for some words: "Use <b>steps</b>", "<font color=\"#c00\">red</font>"
		/// (see Markup.h). Write &amp; and &lt; for a literal & and <.
		QString text;
		/// The step it appears at (see Steps.h); 0: from the slide's start.
		int step = 0;
		/// Indent: 0 for a top-level bullet, 1 under it, ...
		int level = 0;
		/// How it appears at its step.
		Transition transition;
		/// A picture to go with it, shown in the slide's image display
		/// (ImageDisplay.h) once the bullet is shown; empty: none. A relative
		/// path is resolved against the display's folder.
		QUrl image;

		friend bool operator==(Bullet const&, Bullet const&) = default;
	};

	/// A bulleted list on a slide. Its bullets appear one by one as the
	/// presenter steps through the slide, each with its own transition, and
	/// stay. Space for bullets yet to come is kept, so nothing moves as they
	/// appear.
	struct BulletList
	{
		std::vector<Bullet> items;
		/// Placement; default: the template's body box.
		std::optional<PageRect> bounds;
		/// The look of the text; default: the template's body style. Markup
		/// in a bullet's text overrides it for those words.
		std::optional<TextStyle> style;
		/// The marker for each level; deeper levels reuse the last.
		QStringList markers{QStringLiteral("•"), QStringLiteral("–"), QStringLiteral("◦")};
		/// Marker colour; empty: the text's colour.
		QString markerColor;
		/// Space between bullets, as a fraction of the font size.
		double spacing = 0.4;
		/// Indent per level, as a fraction of the font size.
		double indent = 1.5;

		friend bool operator==(BulletList const&, BulletList const&) = default;
	};

	/// Bullets from a short form: one bullet per line, indented two spaces (or
	/// a tab) per level, with an optional leading "-", "*" or "•". Each comes at
	/// the step after the one before (the first at `firstStep`), with
	/// `transition`, unless the line starts with brackets that say otherwise:
	///
	///   "[3] ..."        at step 3
	///   "[type] ..."     typed in, at the next step
	///   "[5 fade] ..."   at step 5, fading in
	///   "[0] ..."        shown from the start
	///
	/// and fields after a "|" that say more about the bullet:
	///
	///   "[left] Frequent slide duplication | image: duplication.svg"
	///
	/// "image" is its picture (Bullet::image): a file path, relative or not,
	/// or a URL ("https://...", "qrc:/..."). Write "\|" for a "|" in the text.
	///
	/// Transition names are as transitionKindName(). Blank lines are skipped.
	std::vector<Bullet> bullets(QStringView text, Transition transition = {}, int firstStep = 1);
} // namespace present::core
