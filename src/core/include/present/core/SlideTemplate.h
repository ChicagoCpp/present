#pragma once

#include "present/core/Branding.h"
#include "present/core/PageRect.h"
#include "present/core/Transition.h"

#include <QDate>
#include <QString>
#include <QUrl>
#include <QVariantMap>

#include <variant>
#include <vector>

// Slide templates: the look of a slide, kept apart from its content. A deck
// holds a dictionary of templates (Presentation::templates()), and each slide
// names the one it uses (Slide::templateKey). A template sets
//
//   - fonts, colours and placement of the title, subtitle and body,
//   - the background: a colour, a gradient and/or an image,
//   - decorations drawn on every slide that uses it: shapes, pictures and
//     text, behind the content or over it, and places for the deck's logo
//     and sponsors (Branding.h),
//   - the footer: on or off, what it says, and a bar showing how far
//     through its chapter the show is (Chapter.h),
//   - how its slides come on (a transition), unless a slide says otherwise.
//
// Sizes are in page pixels (the page is 1920x1080, scaled to the screen) and
// placement in page fractions (PageRect). Colours are strings as QML reads
// them: "#1a1a1a", "#801a1a1a" (with alpha), "white", "transparent".
//
// Text in footers and text decorations can use placeholders, filled in for
// each slide (see expandPlaceholders()):
//   {slide} {count} {title} {date} {step} {stepCount} {presenter}
//   {chapter}: the title of the chapter the slide is in (Chapter.h)
//   {notice}: the deck's standing note for attendees (Branding::notice)
//   {steps}: "  ·  2/4" on a slide with steps, and nothing otherwise

namespace present::core
{
	enum class HAlign
	{
		Left,
		Center,
		Right,
	};

	enum class VAlign
	{
		Top,
		Center,
		Bottom,
	};

	/// How an image fills the box it's given.
	enum class ImageFit
	{
		Stretch, ///< to the box's shape
		Contain, ///< all of it, letterboxed
		Cover,	 ///< all of the box, cropped
		Tile,	 ///< repeated at its own size
	};

	/// A box drawn behind text, to tone down a busy background (an image, a
	/// gradient, decorations) so the text stands out, while some of the
	/// background still shows through. No colour: no box.
	struct Backdrop
	{
		QString color; ///< empty: no backdrop
		/// 0 (invisible) to 1 (solid); e.g. 0.6 of black over a photo.
		double opacity = 0.6;
		/// Space around the text, in page pixels; with fitToText false, around
		/// the text's whole box.
		double padding = 24.0;
		double cornerRadius = 0.0;
		/// Hug the text (its lines, as aligned) rather than fill its box.
		bool fitToText = false;
		QString borderColor; ///< empty: no border
		double borderWidth = 0.0;

		friend bool operator==(Backdrop const&, Backdrop const&) = default;
	};

	/// The look of some text.
	struct TextStyle
	{
		/// Empty: the template's fontFamily.
		QString fontFamily;
		/// The largest size, in page pixels. Text that doesn't fit its box
		/// shrinks, down to minimumScale of this.
		double size = 56.0;
		double minimumScale = 0.4;
		QString color = QStringLiteral("#333333");
		bool bold = false;
		bool italic = false;
		bool uppercase = false;
		HAlign align = HAlign::Left;
		VAlign verticalAlign = VAlign::Top;
		double lineHeight = 1.0;	///< multiple of the font's own
		double letterSpacing = 0.0; ///< page pixels
		Backdrop backdrop;

		friend bool operator==(TextStyle const&, TextStyle const&) = default;
	};

	/// Where a slide's text goes and how it looks.
	struct TextBox
	{
		PageRect bounds;
		TextStyle style;
		bool visible = true;

		friend bool operator==(TextBox const&, TextBox const&) = default;
	};

	struct Background
	{
		QString color = QStringLiteral("white");
		/// A second colour for a gradient from `color`; empty for a plain colour.
		QString gradientTo;
		bool gradientHorizontal = false; ///< left to right, else top to bottom
		/// An image over the colour, filling the page.
		QUrl image;
		ImageFit imageFit = ImageFit::Cover;
		double imageOpacity = 1.0;

		friend bool operator==(Background const&, Background const&) = default;
	};

	/// A shape decoration.
	struct Shape
	{
		enum class Kind
		{
			Rectangle,
			Ellipse,
			Line, ///< from (x, y) to (x + width, y + height) of its bounds
		};
		Kind kind = Kind::Rectangle;
		PageRect bounds;
		QString fill = QStringLiteral("#d0d7de"); ///< unused for lines
		QString stroke;							  ///< empty: no outline
		double strokeWidth = 0.0;				  ///< page pixels; a line's thickness
		double cornerRadius = 0.0;				  ///< page pixels, rectangles only
		double opacity = 1.0;
		double rotation = 0.0; ///< degrees clockwise about the centre

		friend bool operator==(Shape const&, Shape const&) = default;
	};

	/// An image decoration: a logo, a watermark, ...
	struct Picture
	{
		QUrl location;
		PageRect bounds;
		ImageFit fit = ImageFit::Contain;
		double opacity = 1.0;
		double rotation = 0.0;

		friend bool operator==(Picture const&, Picture const&) = default;
	};

	/// A text decoration; may use placeholders.
	struct Label
	{
		QString text;
		PageRect bounds;
		TextStyle style;
		double opacity = 1.0;
		double rotation = 0.0;

		friend bool operator==(Label const&, Label const&) = default;
	};

	/// A panel behind pictures, e.g. white behind dark logos on a dark slide.
	/// Its colour, opacity, corner radius and border are a Backdrop's; its
	/// padding is space kept inside the panel, around the pictures. No colour:
	/// no panel. (fitToText doesn't apply.)
	using Panel = Backdrop;

	/// The deck's main logo (Branding::logo) in a box: put one on every
	/// template that should carry it. Nothing shows when the deck has no logo.
	struct Logo
	{
		PageRect bounds;
		ImageFit fit = ImageFit::Contain;
		Panel panel;
		double opacity = 1.0;
		double rotation = 0.0;

		friend bool operator==(Logo const&, Logo const&) = default;
	};

	/// The deck's sponsors (Branding::sponsors): a label such as "Sponsored by"
	/// over a row of their logos, each fitted into an equal share of the row.
	/// Nothing shows, the label included, when the deck has no sponsors.
	struct Sponsors
	{
		PageRect bounds;
		/// Above the logos; may use placeholders. Empty: no label, all logos.
		QString label = QStringLiteral("Sponsored by");
		TextStyle labelStyle{
			.size = 32.0, .color = QStringLiteral("#94a3b8"), .align = HAlign::Center, .verticalAlign = VAlign::Bottom};
		/// The label's share of the height, from 0 to 1.
		double labelHeight = 0.25;
		/// Between the label and the logos, and between logos, in page pixels.
		double spacing = 32.0;
		/// Behind the row of logos (not the label).
		Panel panel;
		double opacity = 1.0;

		friend bool operator==(Sponsors const&, Sponsors const&) = default;
	};

	using Decoration = std::variant<Shape, Picture, Label, Logo, Sponsors>;

	/// How far through its chapter the show is (Chapter.h): a bar in the
	/// chapter's colour, filled from the left of `bounds` by the share of the
	/// chapter shown so far. Drawn with the footer, on slides in a chapter.
	struct ChapterBar
	{
		bool visible = true;
		/// In page fractions, not the footer's: by default the full width of
		/// the page, along its bottom edge.
		PageRect bounds{.x = 0.0, .y = 0.988, .width = 1.0, .height = 0.012};
		/// Behind the unfilled part, e.g. "#1a000000"; empty: nothing.
		QString trackColor;
		double opacity = 1.0;
		double cornerRadius = 0.0; ///< page pixels
		/// How long the bar takes to grow or shrink to a new step within a
		/// chapter; 0 jumps. Entering another chapter always jumps.
		int animationMs = 350;

		friend bool operator==(ChapterBar const&, ChapterBar const&) = default;
	};

	/// A band of text along the bottom of the page, in three parts; each may use
	/// placeholders.
	struct Footer
	{
		bool visible = true;
		PageRect bounds{.x = 0.025, .y = 0.92, .width = 0.95, .height = 0.05};
		QString left;
		QString center;
		QString right = QStringLiteral("{slide} / {count}{steps}");
		TextStyle style{.size = 32.0, .color = QStringLiteral("#888888"), .verticalAlign = VAlign::Center};
		ChapterBar chapterBar;

		friend bool operator==(Footer const&, Footer const&) = default;
	};

	/// The look of a slide; see the top of this file.
	struct SlideTemplate
	{
		/// For the editor's template list; empty shows the template's key.
		QString displayName;
		/// The font for all text that doesn't name one; empty: the system's.
		QString fontFamily;
		Background background;
		TextBox title{
			.bounds = {.x = 0.0625, .y = 0.08, .width = 0.875, .height = 0.18},
			.style = {.size = 110.0, .color = QStringLiteral("#1a1a1a"), .bold = true, .verticalAlign = VAlign::Bottom},
		};
		TextBox subtitle{
			.bounds = {.x = 0.0625, .y = 0.27, .width = 0.875, .height = 0.08},
			.style = {.size = 56.0, .color = QStringLiteral("#555555")},
		};
		TextBox body{
			.bounds = {.x = 0.0625, .y = 0.33, .width = 0.875, .height = 0.56},
			.style = {.size = 56.0, .color = QStringLiteral("#333333"), .lineHeight = 1.15},
		};
		/// Drawn behind the slide's content, in order.
		std::vector<Decoration> decorations;
		/// Drawn over the slide's content, in order (e.g. a watermark).
		std::vector<Decoration> overlays;
		Footer footer;
		/// How slides using this template come on, unless a slide sets its own
		/// (Slide::entranceTransition). Type plays as Fade for a whole slide.
		Transition transition;

		friend bool operator==(SlideTemplate const&, SlideTemplate const&) = default;
	};

	/// What placeholders stand for on one slide.
	struct PlaceholderValues
	{
		int slide = 0; ///< from 1
		int count = 0;
		QString title;
		int stepIndex = 0;
		int stepCount = 0;
		QDate date = QDate::currentDate();
		QString presenter; ///< Branding::presenter
		QString chapter;   ///< Chapter::title of the slide's chapter
		QString notice;	   ///< Branding::notice
	};

	/// `text` with its placeholders ({slide}, ...) filled in. Unknown ones stay.
	QString expandPlaceholders(QString text, PlaceholderValues const& values);

	/// The template as nested maps and lists for QML: enums as strings ("left",
	/// "cover", "ellipse", ...), URLs as strings, each decoration with a "kind",
	/// empty font families replaced by the template's, and placeholders filled.
	/// A Logo becomes a "picture" of `branding`'s logo, with its "panel";
	/// Sponsors become "sponsors" with "logos": [{name, location}]. Either is
	/// left out when `branding` has nothing for it.
	QVariantMap toVariant(
		SlideTemplate const& slideTemplate, PlaceholderValues const& values, Branding const& branding = {});

	/// A text style for QML, as in the template's map; an empty font family
	/// becomes `fallbackFontFamily` (usually the template's).
	QVariantMap toVariant(TextStyle const& style, QString const& fallbackFontFamily);

	/// "stretch", "contain", "cover" or "tile", as QML reads an image's fit.
	QString imageFitName(ImageFit fit);

	/// A backdrop (or panel) for QML, as in a text style's "backdrop".
	QVariantMap toVariant(Backdrop const& backdrop);

	/// Decorations for QML, as in the template's map ("decorations"), with no
	/// placeholders filled (e.g. an item template's parts; see ItemTemplate.h).
	QVariantList toVariant(std::vector<Decoration> const& decorations, QString const& fallbackFontFamily,
						   Branding const& branding = {});
} // namespace present::core
