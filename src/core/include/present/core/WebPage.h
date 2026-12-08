#pragma once

#include "present/core/PageRect.h"

#include <QString>
#include <QUrl>
#include <QVariantMap>

// A live web page on a slide: the page at `url`, drawn in its box on the
// slide (Qt WebEngine, so it moves with slide transitions like anything
// else), and usable: scroll it, click it, type into it.
//
// Compiler Explorer (godbolt.org) links are first-class: they're recognised
// (site()), read larger by default (godbolt's own text is small for a room),
// and captioned "Compiler Explorer". More is planned (docs/future.md,
// "Web pages and Compiler Explorer").

namespace present::core
{
	struct WebPage
	{
		/// Under the title, above the footer, most of the page's width.
		static constexpr PageRect kDefaultBounds{.x = 0.0625, .y = 0.26, .width = 0.875, .height = 0.64};

		QUrl url;
		PageRect bounds = kDefaultBounds;
		/// The page's zoom (1 = as a browser shows it). 0: automatic, larger
		/// for sites whose text is small for a room (Compiler Explorer).
		double zoom = 0.0;
		/// Clicks, scrolling and typing reach the page. Off: it's a picture.
		bool interactive = true;
		/// A caption bar above the page naming the site and the address.
		bool showAddress = true;

		friend bool operator==(WebPage const&, WebPage const&) = default;
	};

	/// The site, for sites with first-class support: "godbolt" for Compiler
	/// Explorer (godbolt.org and compiler-explorer.com, with any subdomain);
	/// empty for any other.
	QString site(QUrl const& url);

	/// The zoom to show `page` at: its own, else the site's default.
	double effectiveZoom(WebPage const& page);

	/// What the caption shows: "godbolt.org/z/v943eTea4" (no scheme, no
	/// trailing slash).
	QString shortAddress(QUrl const& url);

	/// For QML: url, bounds, zoom (effective), interactive, showAddress,
	/// site, siteName ("Compiler Explorer", or the host) and address.
	QVariantMap toVariant(WebPage const& page);
} // namespace present::core
