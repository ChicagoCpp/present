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

TEST(ViewerPage, EmbedsWebSocketPort) {
    const QByteArray html = remote::viewerPageHtml(4242);
    EXPECT_TRUE(html.contains("const WS_PORT = 4242;"));
    EXPECT_FALSE(html.contains("@WS_PORT@"));
}
