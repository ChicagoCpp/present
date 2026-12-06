#include "present/remote/SlideState.h"

#include "present/core/Presentation.h"
#include "present/core/SlideNavigator.h"
#include "present/remote/ViewerPage.h"

#include <QJsonDocument>
#include <QJsonObject>

#include <gtest/gtest.h>

using namespace present;

TEST(SlideState, SerialisesCurrentSlide) {
    core::Presentation deck;
    deck.appendSlide({.title = "One", .body = "first", .notes = {}});
    deck.appendSlide({.title = "Two", .body = "second", .notes = {}});
    core::SlideNavigator nav(&deck);
    nav.next();

    const QJsonObject json = QJsonDocument::fromJson(remote::slideStateJson(nav)).object();
    EXPECT_EQ(json["index"].toInt(), 1);
    EXPECT_EQ(json["count"].toInt(), 2);
    EXPECT_EQ(json["title"].toString(), "Two");
    EXPECT_EQ(json["body"].toString(), "second");
}

TEST(SlideState, NeverLeaksSpeakerNotesToAudience) {
    core::Presentation deck;
    deck.appendSlide({.title = "T", .body = "B", .notes = "secret"});
    core::SlideNavigator nav(&deck);

    const QByteArray json = remote::slideStateJson(nav);
    EXPECT_FALSE(json.contains("secret"));
    EXPECT_FALSE(QJsonDocument::fromJson(json).object().contains("notes"));
}

TEST(SlideState, IncludesCaptureBoundsOnlyWithACapture) {
    core::Presentation deck;
    deck.appendSlide({.title = "Plain"});
    core::ScreenCapture capture;
    capture.bounds = {.x = 0.5, .y = 0.25, .width = 0.5, .height = 0.5};
    deck.appendSlide({.title = "Live", .screenCapture = capture});
    core::SlideNavigator nav(&deck);

    EXPECT_FALSE(QJsonDocument::fromJson(remote::slideStateJson(nav)).object().contains("captureBounds"));

    nav.next();
    const QJsonObject bounds =
        QJsonDocument::fromJson(remote::slideStateJson(nav)).object()["captureBounds"].toObject();
    EXPECT_DOUBLE_EQ(bounds["x"].toDouble(), 0.5);
    EXPECT_DOUBLE_EQ(bounds["y"].toDouble(), 0.25);
    EXPECT_DOUBLE_EQ(bounds["width"].toDouble(), 0.5);
    EXPECT_DOUBLE_EQ(bounds["height"].toDouble(), 0.5);
}

TEST(ViewerPage, EmbedsWebSocketPort) {
    const QByteArray html = remote::viewerPageHtml(4242);
    EXPECT_TRUE(html.contains("const WS_PORT = 4242;"));
    EXPECT_FALSE(html.contains("@WS_PORT@"));
}
