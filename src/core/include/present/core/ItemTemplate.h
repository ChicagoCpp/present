#pragma once

#include "present/core/SlideTemplate.h"
#include "present/core/Transition.h"

#include <QMap>
#include <QString>

#include <vector>

// Item templates: the look of one item of a slide element, as slide templates
// are the look of a whole slide. An impact list (ImpactList.h) draws each of
// its items with one: a "comment" template, say, draws a card with an avatar,
// a name, the comment and a like count, and each item supplies those as
// fields:
//
//   author: Dana Q. | handle: @danaq | text: Finally, live demos that work!
//
// A template is a box (a size, a background, a border, rounded corners and a
// shadow) with parts drawn in it, in order. Parts are the same shapes,
// pictures and labels as a slide template's decorations, but their bounds are
// fractions of the item's box, not the page. Wherever a part has text, a
// colour or a picture location, "{name}" stands for the item's field `name`:
//
//   Label{.text = "{author}", ...}
//   Shape{.kind = Shape::Kind::Ellipse, .fill = "{avatarColor}", ...}
//   Picture{.location = QUrl("{avatar}"), ...}  // a file path or URL field
//
// A field the item doesn't have is the template's default for it, else empty.
// "{name:n}" is its first n characters: "{author:1}" for an avatar's initial.
//
// The deck keeps item templates in a dictionary, by key, as it does slide
// templates (Presentation::itemTemplates()).

namespace present::core
{
	/// A soft shadow under an item's box. No colour: no shadow.
	struct Shadow
	{
		QString color = QStringLiteral("#000000");
		double opacity = 0.35;
		/// Offset of the shadow from the box, in page pixels at scale 1.
		double offsetX = 0.0;
		double offsetY = 10.0;
		/// How far it blurs, in page pixels at scale 1.
		double blur = 28.0;

		friend bool operator==(Shadow const&, Shadow const&) = default;
	};

	struct ItemTemplate
	{
		/// For lists of templates; empty shows the key.
		QString displayName;
		/// The font of every part that doesn't name one; empty: the system's.
		QString fontFamily;
		/// The item's size in page pixels at scale 1 (the page is 1920x1080).
		double width = 720.0;
		double height = 220.0;

		/// The box. A background of "transparent" (and no border or shadow)
		/// leaves only the parts, e.g. a sticker made of a picture alone.
		QString background = QStringLiteral("#ffffff");
		QString borderColor; ///< empty: no border
		double borderWidth = 0.0;
		double cornerRadius = 16.0; ///< page pixels
		Shadow shadow;

		/// Drawn in the box, in order; bounds in fractions of the box.
		std::vector<Decoration> parts;
		/// Fields' values when an item doesn't give them.
		QMap<QString, QString> defaults;

		/// How items with this template appear, unless an item sets its own.
		Transition transition{.kind = Transition::Kind::Pop, .durationMs = 350};

		friend bool operator==(ItemTemplate const&, ItemTemplate const&) = default;
	};

	/// `text` with each "{name}" replaced by `fields[name]`, else
	/// `defaults[name]`, else nothing; "{name:n}" by its first n characters.
	/// Braces around anything else ("{ }", "{a b}") are left alone.
	QString expandFields(QString const& text, QMap<QString, QString> const& fields,
						 QMap<QString, QString> const& defaults = {});

	/// The part with its fields filled in: a label's text and colours, a
	/// shape's fill and stroke, a picture's location (a field holding a file
	/// path becomes a file URL).
	Decoration withFields(Decoration part, QMap<QString, QString> const& fields,
						  QMap<QString, QString> const& defaults = {});

	/// The look of an item with `fields`, for QML: width, height, background,
	/// borderColor, borderWidth, cornerRadius, fontFamily, shadow (a map as
	/// Shadow), and parts (as toVariant(SlideTemplate)'s decorations).
	QVariantMap toVariant(ItemTemplate const& itemTemplate, QMap<QString, QString> const& fields,
						  Branding const& branding = {});
} // namespace present::core
