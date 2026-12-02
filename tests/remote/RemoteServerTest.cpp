// Integration tests: real sockets on localhost, real HTTP and WebSocket clients.
#include "present/remote/RemoteServer.h"

#include "TestHelpers.h"
#include "present/core/Presentation.h"
#include "present/core/SlideNavigator.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QWebSocket>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <httplib.h>

using namespace present;
using ::testing::HasSubstr;

namespace {

class RemoteServerTest : public ::testing::Test {
protected:
    void SetUp() override {
        deck.appendSlide({.title = "Hello", .body = "world", .notes = "psst"});
        deck.appendSlide({.title = "Second", .body = {}, .notes = {}});
        // Loopback only: tests shouldn't expose ports or trigger firewall prompts.
        ASSERT_TRUE(server.start(QHostAddress::LocalHost));
    }

    httplib::Client http() const { return httplib::Client("127.0.0.1", server.httpPort()); }

    core::Presentation deck;
    core::SlideNavigator nav{&deck};
    remote::RemoteServer server{&nav};
};

} // namespace

TEST_F(RemoteServerTest, ReportsBoundPortsAndUrl) {
    EXPECT_TRUE(server.isRunning());
    EXPECT_NE(server.httpPort(), 0);
    EXPECT_NE(server.webSocketPort(), 0);
    ASSERT_EQ(server.viewerUrls().size(), 1);
    EXPECT_EQ(server.viewerUrls().front().port(), server.httpPort());
}

TEST_F(RemoteServerTest, ServesViewerPage) {
    auto res = http().Get("/");
    ASSERT_TRUE(res) << httplib::to_string(res.error());
    EXPECT_EQ(res->status, 200);
    EXPECT_THAT(res->body, HasSubstr("WS_PORT = " + std::to_string(server.webSocketPort())));
}

TEST_F(RemoteServerTest, StateEndpointTracksNavigation) {
    nav.next();
    auto res = http().Get("/api/state");
    ASSERT_TRUE(res);
    const auto json = QJsonDocument::fromJson(QByteArray::fromStdString(res->body)).object();
    EXPECT_EQ(json["title"].toString(), "Second");
}

TEST_F(RemoteServerTest, WebSocketClientReceivesInitialStateAndUpdates) {
    QWebSocket client;
    QStringList messages;
    QObject::connect(&client, &QWebSocket::textMessageReceived,
                     [&](const QString& m) { messages << m; });

    client.open(QUrl(QStringLiteral("ws://127.0.0.1:%1").arg(server.webSocketPort())));
    ASSERT_TRUE(test::waitFor([&] { return messages.size() >= 1; })) << "no initial state";
    EXPECT_THAT(messages.front().toStdString(), HasSubstr("Hello"));
    EXPECT_THAT(messages.front().toStdString(), ::testing::Not(HasSubstr("psst")));
    EXPECT_EQ(server.clientCount(), 1);

    nav.next();
    ASSERT_TRUE(test::waitFor([&] { return messages.size() >= 2; })) << "no update pushed";
    EXPECT_THAT(messages.back().toStdString(), HasSubstr("Second"));
}

TEST_F(RemoteServerTest, StopReleasesPorts) {
    const quint16 port = server.httpPort();
    server.stop();
    EXPECT_FALSE(server.isRunning());
    EXPECT_FALSE(httplib::Client("127.0.0.1", port).Get("/")) << "HTTP should be down after stop()";
    // Restarting on the same port proves it was released.
    EXPECT_TRUE(server.start(QHostAddress::LocalHost, port));
}
