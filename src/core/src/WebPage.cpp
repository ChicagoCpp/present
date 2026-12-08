#include "present/core/WebPage.h"

namespace present::core
{
	namespace
	{
		/// `host` is `domain` or a subdomain of it ("www.godbolt.org").
		bool isWithin(QString const& host, QString const& domain)
		{
			return host == domain || host.endsWith(QLatin1Char('.') + domain);
		}

		/// Compiler Explorer's own text is small for a room; this reads from
		/// the back without hiding much of the source and the assembly.
		constexpr double kGodboltZoom = 1.4;
	} // namespace

	QString site(QUrl const& url)
	{
		QString const host = url.host().toLower();
		if (isWithin(host, QStringLiteral("godbolt.org")) || isWithin(host, QStringLiteral("compiler-explorer.com")))
		{
			return QStringLiteral("godbolt");
		}
		return {};
	}

	double effectiveZoom(WebPage const& page)
	{
		if (page.zoom > 0.0)
		{
			return page.zoom;
		}
		return site(page.url) == QLatin1String("godbolt") ? kGodboltZoom : 1.0;
	}

	QString shortAddress(QUrl const& url)
	{
		QString address = url.toString(QUrl::RemoveScheme | QUrl::RemoveUserInfo | QUrl::StripTrailingSlash);
		while (address.startsWith(QLatin1Char('/')))
		{
			address.remove(0, 1);
		}
		return address;
	}

	QVariantMap toVariant(WebPage const& page)
	{
		QString const which = site(page.url);
		return {
			{QStringLiteral("url"), page.url.toString()},
			{QStringLiteral("bounds"), page.bounds.toRectF()},
			{QStringLiteral("zoom"), effectiveZoom(page)},
			{QStringLiteral("interactive"), page.interactive},
			{QStringLiteral("showAddress"), page.showAddress},
			{QStringLiteral("site"), which},
			{QStringLiteral("siteName"),
			 which == QLatin1String("godbolt") ? QStringLiteral("Compiler Explorer") : page.url.host()},
			{QStringLiteral("address"), shortAddress(page.url)},
		};
	}
} // namespace present::core
