#pragma once

#include <QString>
#include <QUrl>

#include <vector>

namespace present::core
{
	/// A sponsor or affiliate shown in a template's Sponsors area.
	struct Sponsor
	{
		QString name; ///< shown instead of the logo when there is none, or it won't load
		QUrl logo;	  ///< any image Qt reads; a transparent PNG or an SVG looks best

		friend bool operator==(Sponsor const&, Sponsor const&) = default;
	};

	/// Who the deck belongs to and who supports it: kept with the deck
	/// (Presentation::branding()), not the templates, so one template serves
	/// decks with different logos. A template decides where they go, with its
	/// Logo and Sponsors decorations (SlideTemplate.h); a template without them
	/// shows neither, which is how a sponsor appears on the title slide only.
	struct Branding
	{
		/// Who is presenting: the {presenter} placeholder in template text.
		QString presenter;
		/// The deck's main logo: the presenter's, their group's or the event's.
		QUrl logo;
		/// In the order shown.
		std::vector<Sponsor> sponsors;
		/// A standing note for attendees, e.g. "Ask questions in Discord:
		/// https://discord.gg/...": the {notice} placeholder. Kept with the
		/// deck, like the logo, so it's set once per event and every template
		/// that shows {notice} (usually in its footer) picks it up.
		QString notice;

		friend bool operator==(Branding const&, Branding const&) = default;
	};
} // namespace present::core
