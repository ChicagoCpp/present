// PDF documents on slides: the pages and parts of pages shown at each step.
#include "present/core/PdfView.h"
#include "present/core/Presentation.h"
#include "present/core/SlideNavigator.h"

#include <gtest/gtest.h>

using namespace present::core;

TEST(PdfView, ShortFormGivesPagesAndWhereOnThem)
{
	std::vector<PdfPage> const pages = pdfPages(u"1 | 3 top | 3 @.55 | 5: 7 0,.2,.5,.3 | 9 bottom");
	ASSERT_EQ(pages.size(), 5u);

	EXPECT_EQ(pages[0], (PdfPage{.step = 0, .page = 1})) << "the first part is the slide as first shown";
	EXPECT_EQ(pages[1], (PdfPage{.step = 1, .page = 3, .region = {}, .fitWidth = true}));
	EXPECT_EQ(pages[2].step, 2);
	EXPECT_TRUE(pages[2].fitWidth);
	EXPECT_DOUBLE_EQ(pages[2].region.y, 0.55);
	EXPECT_EQ(pages[3], (PdfPage{.step = 5, .page = 7, .region = {0.0, 0.2, 0.5, 0.3}}));
	EXPECT_EQ(pages[4].step, 6) << "follows the numbered step";
	EXPECT_TRUE(pages[4].fitWidth);
	EXPECT_DOUBLE_EQ(pages[4].region.y, 1.0);
}

TEST(PdfView, BadPartsAreSkipped)
{
	std::vector<PdfPage> const pages = pdfPages(u"0 | 2 sideways | x | 3 @1.5 | 4 0,0,1 | 2: 5");
	ASSERT_EQ(pages.size(), 1u);
	EXPECT_EQ(pages[0], (PdfPage{.step = 2, .page = 5}));
	EXPECT_TRUE(pdfPages(QStringView()).empty());
}

TEST(PdfView, HoldsTheLatestPageAtOrBeforeTheStep)
{
	PdfView const view{.pages = pdfPages(u"1: 2 | 3: 4 top")};
	EXPECT_EQ(pdfPageAt(view, 0), PdfPage{}) << "before any: the first page, whole";
	EXPECT_EQ(pdfPageAt(view, 1).page, 2);
	EXPECT_EQ(pdfPageAt(view, 2).page, 2);
	EXPECT_EQ(pdfPageAt(view, 3).page, 4);
	EXPECT_EQ(pdfPageAt(view, 9).page, 4);
}

TEST(PdfView, RecognisesCommitteePapers)
{
	EXPECT_EQ(paperNumber(QUrl(QStringLiteral(
				  "https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p2971r3.pdf"))),
			  QStringLiteral("P2971R3"));
	EXPECT_EQ(paperNumber(QUrl::fromLocalFile(QStringLiteral("C:/papers/N4950.pdf"))), QStringLiteral("N4950"));
	EXPECT_TRUE(paperNumber(QUrl(QStringLiteral("https://example.com/slides.pdf"))).isEmpty());
	EXPECT_TRUE(paperNumber(QUrl(QStringLiteral("https://example.com/p2971r3.html"))).isEmpty());
}

TEST(PdfView, StepsComeFromTheSlideAndReachQml)
{
	Presentation deck;
	deck.appendSlide({.pdfViews = {PdfView{
						  .source = QUrl(QStringLiteral("https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p2971r3.pdf")),
						  .pages = pdfPages(u"1 | 2 top | 4: 3")}}});
	EXPECT_EQ(deck.slide(0).steps(), (std::vector<int>{1, 4}));

	SlideNavigator navigator(&deck);
	ASSERT_EQ(navigator.pdfViews().size(), 1);
	QVariantMap shown = navigator.pdfViews().front().toMap();
	EXPECT_EQ(shown.value(QStringLiteral("page")).toInt(), 1);
	EXPECT_EQ(shown.value(QStringLiteral("paper")).toString(), QStringLiteral("P2971R3"));
	EXPECT_EQ(shown.value(QStringLiteral("fileName")).toString(), QStringLiteral("p2971r3.pdf"));

	navigator.next();
	shown = navigator.pdfViews().front().toMap();
	EXPECT_EQ(shown.value(QStringLiteral("page")).toInt(), 2);
	EXPECT_TRUE(shown.value(QStringLiteral("fitWidth")).toBool());
}
