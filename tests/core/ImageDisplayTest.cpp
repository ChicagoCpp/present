// Bullets with pictures, and the image display that shows the latest one.
#include "present/core/BulletList.h"
#include "present/core/ImageDisplay.h"
#include "present/core/Presentation.h"
#include "present/core/SlideNavigator.h"

#include <QDir>
#include <QVariantList>

#include <gtest/gtest.h>

using namespace present::core;

TEST(BulletPictures, AnImageFieldAfterABar) {
    const std::vector<Bullet> items = bullets(u"[left] Duplication | image: dup.svg\n"
                                              u"No picture\n"
                                              u"Pipes \\| stay | image: https://example.com/a.png\n"
                                              u"Absolute | image: C:/talk/pictures/b.png\n");
    ASSERT_EQ(items.size(), 4u);
    EXPECT_EQ(items[0].text, QStringLiteral("Duplication"));
    EXPECT_EQ(items[0].transition.kind, Transition::Kind::SlideFromLeft);
    EXPECT_EQ(items[0].image, QUrl(QStringLiteral("dup.svg")));
    EXPECT_TRUE(items[0].image.isRelative());
    EXPECT_TRUE(items[1].image.isEmpty());
    EXPECT_EQ(items[2].text, QStringLiteral("Pipes | stay"));
    EXPECT_EQ(items[2].image, QUrl(QStringLiteral("https://example.com/a.png")));
    // A drive letter isn't a URL scheme.
    EXPECT_TRUE(items[3].image.isLocalFile());
    EXPECT_EQ(QDir::fromNativeSeparators(items[3].image.toLocalFile()), QStringLiteral("C:/talk/pictures/b.png"));
}

TEST(ImageDisplays, ShowTheLatestRevealedBulletsPicture) {
    const std::vector<BulletList> lists{
        BulletList{.items = bullets(u"One | image: one.png\nTwo\nThree | image: three.png\n")}};
    const ImageDisplay display{.image = QUrl("start.png")};
    EXPECT_EQ(imageAt(display, lists, 0), QUrl("start.png")); // before any bullet
    EXPECT_EQ(imageAt(display, lists, 1), QUrl("one.png"));
    EXPECT_EQ(imageAt(display, lists, 2), QUrl("one.png")); // no picture: the last one stays
    EXPECT_EQ(imageAt(display, lists, 3), QUrl("three.png"));
    EXPECT_EQ(imageAt(display, lists, 9), QUrl("three.png"));
    EXPECT_TRUE(imageAt(ImageDisplay{}, lists, 0).isEmpty());
}

TEST(ImageDisplays, ByStepNotOrderAndOneListIfAsked) {
    const std::vector<BulletList> lists{
        BulletList{.items = bullets(u"[3] Late | image: late.png\n[1] Early | image: early.png\n")},
        BulletList{.items = bullets(u"[2] Other | image: other.png\n")},
    };
    EXPECT_EQ(imageAt(ImageDisplay{}, lists, 2), QUrl("other.png"));
    EXPECT_EQ(imageAt(ImageDisplay{}, lists, 3), QUrl("late.png"));
    const ImageDisplay firstListOnly{.list = 0};
    EXPECT_EQ(imageAt(firstListOnly, lists, 2), QUrl("early.png"));
}

TEST(ImageDisplays, RelativePicturesAreInTheDisplaysFolder) {
    const std::vector<BulletList> lists{BulletList{
        .items = bullets(u"A | image: pictures/a.png\nB | image: https://example.com/b.png\n")}};
    const ImageDisplay display{.folder = QUrl::fromLocalFile(QStringLiteral("C:/talk/"))};
    EXPECT_EQ(imageAt(display, lists, 1), QUrl::fromLocalFile(QStringLiteral("C:/talk/pictures/a.png")));
    EXPECT_EQ(imageAt(display, lists, 2), QUrl(QStringLiteral("https://example.com/b.png")));
}

TEST(ImageDisplays, TheNavigatorGivesThePictureForTheCurrentStep) {
    Presentation deck;
    deck.appendSlide({.bullets = {BulletList{.items = bullets(u"One | image: one.png\nTwo | image: two.png\n")}},
                      .imageDisplays = {ImageDisplay{.change = {.kind = Transition::Kind::SlideFromRight}}}});
    SlideNavigator navigator(&deck);
    int looks = 0;
    QObject::connect(&navigator, &SlideNavigator::lookChanged, [&] { ++looks; });

    auto shown = [&] { return navigator.imageDisplays().value(0).toMap(); };
    EXPECT_EQ(shown()[QStringLiteral("image")].toString(), QString());
    EXPECT_EQ(shown()[QStringLiteral("transition")].toMap()[QStringLiteral("kind")].toString(), QStringLiteral("right"));
    EXPECT_EQ(shown()[QStringLiteral("fit")].toString(), QStringLiteral("contain"));
    EXPECT_EQ(shown()[QStringLiteral("bounds")].toRectF(), ImageDisplay::kDefaultBounds.toRectF());

    navigator.next();
    EXPECT_EQ(shown()[QStringLiteral("image")].toString(), QStringLiteral("one.png"));
    navigator.next();
    EXPECT_EQ(shown()[QStringLiteral("image")].toString(), QStringLiteral("two.png"));
    navigator.previous();
    EXPECT_EQ(shown()[QStringLiteral("image")].toString(), QStringLiteral("one.png"));
    EXPECT_GE(looks, 3); // QML re-reads the displays on lookChanged
}
