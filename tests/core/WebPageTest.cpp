// Web pages on slides, with Compiler Explorer links recognised.
#include "present/core/Presentation.h"
#include "present/core/SlideNavigator.h"
#include "present/core/WebPage.h"

#include <gtest/gtest.h>

using namespace present::core;

TEST(WebPage, RecognisesCompilerExplorer)
{
	EXPECT_EQ(site(QUrl(QStringLiteral("https://godbolt.org/z/v943eTea4"))), QStringLiteral("godbolt"));
	EXPECT_EQ(site(QUrl(QStringLiteral("https://www.godbolt.org/"))), QStringLiteral("godbolt"));
	EXPECT_EQ(site(QUrl(QStringLiteral("https://GODBOLT.org/e#abc"))), QStringLiteral("godbolt"));
	EXPECT_EQ(site(QUrl(QStringLiteral("https://compiler-explorer.com/z/abc"))), QStringLiteral("godbolt"));
	EXPECT_TRUE(site(QUrl(QStringLiteral("https://notgodbolt.org/z/abc"))).isEmpty()) << "not a subdomain";
	EXPECT_TRUE(site(QUrl(QStringLiteral("https://cppreference.com"))).isEmpty());
}

TEST(WebPage, ZoomIsTheirOwnElseTheSites)
{
	WebPage godbolt{.url = QUrl(QStringLiteral("https://godbolt.org/z/v943eTea4"))};
	EXPECT_GT(effectiveZoom(godbolt), 1.0) << "larger than a browser, for a room";
	godbolt.zoom = 0.9;
	EXPECT_DOUBLE_EQ(effectiveZoom(godbolt), 0.9);
	EXPECT_DOUBLE_EQ(effectiveZoom(WebPage{.url = QUrl(QStringLiteral("https://isocpp.org"))}), 1.0);
}

TEST(WebPage, CaptionShowsTheSiteAndAShortAddress)
{
	QVariantMap const shown = toVariant(WebPage{.url = QUrl(QStringLiteral("https://godbolt.org/z/v943eTea4/"))});
	EXPECT_EQ(shown.value(QStringLiteral("siteName")).toString(), QStringLiteral("Compiler Explorer"));
	EXPECT_EQ(shown.value(QStringLiteral("address")).toString(), QStringLiteral("godbolt.org/z/v943eTea4"));
	EXPECT_EQ(shown.value(QStringLiteral("bounds")).toRectF(), WebPage::kDefaultBounds.toRectF());

	QVariantMap const other = toVariant(WebPage{.url = QUrl(QStringLiteral("https://isocpp.org/blog"))});
	EXPECT_EQ(other.value(QStringLiteral("siteName")).toString(), QStringLiteral("isocpp.org"));
	EXPECT_EQ(other.value(QStringLiteral("site")).toString(), QString());
}

TEST(WebPage, NavigatorListsTheSlidesPages)
{
	Presentation deck;
	deck.appendSlide({.title = QStringLiteral("No page")});
	deck.appendSlide({.webPages = {WebPage{.url = QUrl(QStringLiteral("https://godbolt.org/z/v943eTea4"))}}});
	SlideNavigator navigator(&deck);

	EXPECT_TRUE(navigator.webPages().isEmpty());
	navigator.next();
	ASSERT_EQ(navigator.webPages().size(), 1);
	EXPECT_EQ(navigator.webPages().front().toMap().value(QStringLiteral("url")).toString(),
			  QStringLiteral("https://godbolt.org/z/v943eTea4"));
}
