#include "present/core/SlideTemplate.h"

#include <QLocale>
#include <QVariantList>

namespace present::core
{
	namespace
	{
		QString name(HAlign align)
		{
			switch (align)
			{
			case HAlign::Left: return QStringLiteral("left");
			case HAlign::Center: return QStringLiteral("center");
			case HAlign::Right: return QStringLiteral("right");
			}
			return QStringLiteral("left");
		}

		QString name(VAlign align)
		{
			switch (align)
			{
			case VAlign::Top: return QStringLiteral("top");
			case VAlign::Center: return QStringLiteral("center");
			case VAlign::Bottom: return QStringLiteral("bottom");
			}
			return QStringLiteral("top");
		}

		QString name(ImageFit fit)
		{
			switch (fit)
			{
			case ImageFit::Stretch: return QStringLiteral("stretch");
			case ImageFit::Contain: return QStringLiteral("contain");
			case ImageFit::Cover: return QStringLiteral("cover");
			case ImageFit::Tile: return QStringLiteral("tile");
			}
			return QStringLiteral("contain");
		}

		QString name(Shape::Kind kind)
		{
			switch (kind)
			{
			case Shape::Kind::Rectangle: return QStringLiteral("rectangle");
			case Shape::Kind::Ellipse: return QStringLiteral("ellipse");
			case Shape::Kind::Line: return QStringLiteral("line");
			}
			return QStringLiteral("rectangle");
		}

		/// Turns a template into QML's maps, filling in fonts and placeholders.
		class Converter
		{
		public:
			Converter(SlideTemplate const& slideTemplate, PlaceholderValues const& values, Branding const& branding)
				: m_template(slideTemplate)
				, m_values(values)
				, m_branding(branding)
			{
			}

			QVariantMap style(TextStyle const& style) const
			{
				return {
					{QStringLiteral("fontFamily"), style.fontFamily.isEmpty() ? m_template.fontFamily : style.fontFamily},
					{QStringLiteral("size"), style.size},
					{QStringLiteral("minimumSize"), style.size * style.minimumScale},
					{QStringLiteral("color"), style.color},
					{QStringLiteral("bold"), style.bold},
					{QStringLiteral("italic"), style.italic},
					{QStringLiteral("uppercase"), style.uppercase},
					{QStringLiteral("align"), name(style.align)},
					{QStringLiteral("verticalAlign"), name(style.verticalAlign)},
					{QStringLiteral("lineHeight"), style.lineHeight},
					{QStringLiteral("letterSpacing"), style.letterSpacing},
					{QStringLiteral("backdrop"), backdrop(style.backdrop)},
				};
			}

			static QVariantMap backdrop(Backdrop const& backdrop)
			{
				return {
					{QStringLiteral("color"), backdrop.color},
					{QStringLiteral("opacity"), backdrop.opacity},
					{QStringLiteral("padding"), backdrop.padding},
					{QStringLiteral("cornerRadius"), backdrop.cornerRadius},
					{QStringLiteral("fitToText"), backdrop.fitToText},
					{QStringLiteral("borderColor"), backdrop.borderColor},
					{QStringLiteral("borderWidth"), backdrop.borderWidth},
				};
			}

			QVariantMap textBox(TextBox const& box) const
			{
				return {
					{QStringLiteral("bounds"), box.bounds.toRectF()},
					{QStringLiteral("style"), style(box.style)},
					{QStringLiteral("visible"), box.visible},
				};
			}

			QVariantMap background(Background const& background) const
			{
				return {
					{QStringLiteral("color"), background.color},
					{QStringLiteral("gradientTo"), background.gradientTo},
					{QStringLiteral("gradientHorizontal"), background.gradientHorizontal},
					{QStringLiteral("image"), background.image.toString()},
					{QStringLiteral("imageFit"), name(background.imageFit)},
					{QStringLiteral("imageOpacity"), background.imageOpacity},
				};
			}

			QVariantMap operator()(Shape const& shape) const
			{
				return {
					{QStringLiteral("kind"), name(shape.kind)},
					{QStringLiteral("bounds"), shape.bounds.toRectF()},
					{QStringLiteral("fill"), shape.fill},
					{QStringLiteral("stroke"), shape.stroke},
					{QStringLiteral("strokeWidth"), shape.strokeWidth},
					{QStringLiteral("cornerRadius"), shape.cornerRadius},
					{QStringLiteral("opacity"), shape.opacity},
					{QStringLiteral("rotation"), shape.rotation},
				};
			}

			QVariantMap operator()(Picture const& picture) const
			{
				return {
					{QStringLiteral("kind"), QStringLiteral("picture")},
					{QStringLiteral("location"), picture.location.toString()},
					{QStringLiteral("bounds"), picture.bounds.toRectF()},
					{QStringLiteral("fit"), name(picture.fit)},
					{QStringLiteral("opacity"), picture.opacity},
					{QStringLiteral("rotation"), picture.rotation},
				};
			}

			QVariantMap operator()(Label const& label) const
			{
				return {
					{QStringLiteral("kind"), QStringLiteral("label")},
					{QStringLiteral("text"), expandPlaceholders(label.text, m_values)},
					{QStringLiteral("bounds"), label.bounds.toRectF()},
					{QStringLiteral("style"), style(label.style)},
					{QStringLiteral("opacity"), label.opacity},
					{QStringLiteral("rotation"), label.rotation},
				};
			}

			QVariantMap operator()(Logo const& logo) const
			{
				if (m_branding.logo.isEmpty())
				{
					return {};
				}
				return {
					{QStringLiteral("kind"), QStringLiteral("picture")},
					{QStringLiteral("location"), m_branding.logo.toString()},
					{QStringLiteral("bounds"), logo.bounds.toRectF()},
					{QStringLiteral("fit"), name(logo.fit)},
					{QStringLiteral("panel"), backdrop(logo.panel)},
					{QStringLiteral("opacity"), logo.opacity},
					{QStringLiteral("rotation"), logo.rotation},
				};
			}

			QVariantMap operator()(Sponsors const& sponsors) const
			{
				if (m_branding.sponsors.empty())
				{
					return {};
				}
				QVariantList logos;
				for (Sponsor const& sponsor : m_branding.sponsors)
				{
					logos.append(QVariantMap{
						{QStringLiteral("name"), sponsor.name},
						{QStringLiteral("location"), sponsor.logo.toString()},
					});
				}
				return {
					{QStringLiteral("kind"), QStringLiteral("sponsors")},
					{QStringLiteral("bounds"), sponsors.bounds.toRectF()},
					{QStringLiteral("label"), expandPlaceholders(sponsors.label, m_values)},
					{QStringLiteral("labelStyle"), style(sponsors.labelStyle)},
					{QStringLiteral("labelHeight"), sponsors.label.isEmpty() ? 0.0 : sponsors.labelHeight},
					{QStringLiteral("spacing"), sponsors.spacing},
					{QStringLiteral("panel"), backdrop(sponsors.panel)},
					{QStringLiteral("opacity"), sponsors.opacity},
					{QStringLiteral("logos"), logos},
				};
			}

			QVariantList decorations(std::vector<Decoration> const& decorations) const
			{
				QVariantList list;
				for (Decoration const& decoration : decorations)
				{
					// Empty: nothing to show (a Logo or Sponsors with no branding).
					if (QVariantMap map = std::visit(*this, decoration); !map.isEmpty())
					{
						list.append(map);
					}
				}
				return list;
			}

			QVariantMap footer(Footer const& footer) const
			{
				return {
					{QStringLiteral("visible"), footer.visible},
					{QStringLiteral("bounds"), footer.bounds.toRectF()},
					{QStringLiteral("left"), expandPlaceholders(footer.left, m_values)},
					{QStringLiteral("center"), expandPlaceholders(footer.center, m_values)},
					{QStringLiteral("right"), expandPlaceholders(footer.right, m_values)},
					{QStringLiteral("style"), style(footer.style)},
					{QStringLiteral("chapterBar"), chapterBar(footer.chapterBar)},
				};
			}

			static QVariantMap chapterBar(ChapterBar const& bar)
			{
				return {
					{QStringLiteral("visible"), bar.visible},
					{QStringLiteral("bounds"), bar.bounds.toRectF()},
					{QStringLiteral("trackColor"), bar.trackColor},
					{QStringLiteral("opacity"), bar.opacity},
					{QStringLiteral("cornerRadius"), bar.cornerRadius},
					{QStringLiteral("animationMs"), bar.animationMs},
				};
			}

			QVariantMap all() const
			{
				return {
					{QStringLiteral("fontFamily"), m_template.fontFamily},
					{QStringLiteral("background"), background(m_template.background)},
					{QStringLiteral("title"), textBox(m_template.title)},
					{QStringLiteral("subtitle"), textBox(m_template.subtitle)},
					{QStringLiteral("body"), textBox(m_template.body)},
					{QStringLiteral("decorations"), decorations(m_template.decorations)},
					{QStringLiteral("overlays"), decorations(m_template.overlays)},
					{QStringLiteral("footer"), footer(m_template.footer)},
				};
			}

		private:
			SlideTemplate const& m_template;
			PlaceholderValues const& m_values;
			Branding const& m_branding;
		};
	} // namespace

	QString expandPlaceholders(QString text, PlaceholderValues const& values)
	{
		if (!text.contains(u'{'))
		{
			return text;
		}
		QString const steps = values.stepCount > 0
								  ? QStringLiteral("  ·  %1/%2").arg(values.stepIndex).arg(values.stepCount)
								  : QString();
		// Names and titles last, so braces in them stay as they are.
		return text.replace(QStringLiteral("{slide}"), QString::number(values.slide))
			.replace(QStringLiteral("{count}"), QString::number(values.count))
			.replace(QStringLiteral("{stepCount}"), QString::number(values.stepCount))
			.replace(QStringLiteral("{steps}"), steps)
			.replace(QStringLiteral("{step}"), QString::number(values.stepIndex))
			.replace(QStringLiteral("{date}"), QLocale().toString(values.date, QLocale::LongFormat))
			.replace(QStringLiteral("{presenter}"), values.presenter)
			.replace(QStringLiteral("{chapter}"), values.chapter)
			.replace(QStringLiteral("{notice}"), values.notice)
			.replace(QStringLiteral("{title}"), values.title);
	}

	QVariantMap toVariant(SlideTemplate const& slideTemplate, PlaceholderValues const& values, Branding const& branding)
	{
		return Converter(slideTemplate, values, branding).all();
	}

	QVariantMap toVariant(TextStyle const& style, QString const& fallbackFontFamily)
	{
		SlideTemplate fonts;
		fonts.fontFamily = fallbackFontFamily;
		PlaceholderValues const none;
		Branding const noBranding;
		return Converter(fonts, none, noBranding).style(style);
	}

	QString imageFitName(ImageFit fit)
	{
		return name(fit);
	}

	QVariantMap toVariant(Backdrop const& backdrop)
	{
		return Converter::backdrop(backdrop);
	}

	QVariantList toVariant(
		std::vector<Decoration> const& decorations, QString const& fallbackFontFamily, Branding const& branding)
	{
		SlideTemplate fonts;
		fonts.fontFamily = fallbackFontFamily;
		PlaceholderValues const none;
		return Converter(fonts, none, branding).decorations(decorations);
	}
} // namespace present::core
