#include "present/core/SchemeBridge.h"

#include "present/core/Presentation.h"
#include "present/core/SlideNavigator.h"


namespace present::core
{
	namespace
	{
		/// A colour as a template stores it: a name ("white") through, a hex
		/// colour in #rrggbb form. Empty when `text` isn't a colour.
		QString normalisedColor(QString const& text)
		{
			QString const trimmed = text.trimmed();
			if (trimmed.isEmpty())
			{
				return {};
			}
			// A colour name ("white", "tomato") goes through as written; QML
			// resolves it, and core is QtCore-only so it can't check names
			// itself (QColor is in QtGui). A hex colour, with or without the
			// leading '#', is checked and normalised to "#rrggbb" (or
			// "#rrggbbaa"), the forms QML reads.
			bool name = !trimmed.isEmpty() && trimmed[0].isLetter();
			for (QChar const c : trimmed)
			{
				if (!(c.isLetter() || c == u' '))
				{
					name = false;
					break;
				}
			}
			if (name)
			{
				return trimmed.toLower();
			}
			QString hex = trimmed;
			if (hex.startsWith(u'#'))
			{
				hex.remove(0, 1);
			}
			if (hex.size() != 6 && hex.size() != 8)
			{
				return {};
			}
			for (QChar const c : hex)
			{
				if (!((c >= u'0' && c <= u'9') || (c >= u'a' && c <= u'f') || (c >= u'A' && c <= u'F')))
				{
					return {};
				}
			}
			return QStringLiteral("#") + hex.toLower();
		}
	} // namespace

	SchemeBridge::SchemeBridge(SlideNavigator* navigator, Presentation* presentation, QObject* parent)
		: QObject(parent)
		, m_navigator(navigator)
		, m_presentation(presentation)
	{
	}

	bool SchemeBridge::setSlideBackgroundColor(QString const& color)
	{
		if (!m_navigator->hasCurrent())
		{
			return false;
		}
		QString const normalised = normalisedColor(color);
		if (normalised.isEmpty())
		{
			return false;
		}
		int const index = m_navigator->currentIndex();
		Slide slide = m_navigator->currentSlide();
		// The rest of the background (a gradient's second colour, an image)
		// stays as the template has it on the first change; a slide that
		// already has its own background just changes colour.
		Background background = slide.background.value_or(m_presentation->templateFor(slide).background);
		if (background.color == normalised)
		{
			return true;
		}
		background.color = normalised;
		slide.background = background;
		m_presentation->setSlide(index, slide);
		// setSlide() already told the navigator, which repaints the views; the
		// editor's own fields don't show a colour, so nothing else to do.
		emit changed();
		return true;
	}

	QString SchemeBridge::slideBackgroundColor() const
	{
		if (!m_navigator->hasCurrent())
		{
			return {};
		}
		Slide const slide = m_navigator->currentSlide();
		if (slide.background)
		{
			return slide.background->color;
		}
		return m_presentation->templateFor(slide).background.color;
	}
} // namespace present::core
