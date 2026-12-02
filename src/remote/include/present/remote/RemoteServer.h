#pragma once

#include <QByteArray>
#include <QHostAddress>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QUrl>

#include <memory>
#include <mutex>
#include <thread>

class QWebSocket;
class QWebSocketServer;

namespace httplib {
class Server;
} // namespace httplib

namespace present::core {
class SlideNavigator;
} // namespace present::core

namespace present::remote {

/// Serves the current slide to audience browsers on the local network.
///
/// Threading: the HTTP server (cpp-httplib) blocks, so it runs on its own
/// std::thread and only reads immutable data or the mutex-guarded state
/// snapshot. Everything Qt (WebSockets, the navigator) stays on the thread that
/// owns this object, driven by the Qt event loop.
class RemoteServer : public QObject {
    Q_OBJECT

public:
    explicit RemoteServer(core::SlideNavigator* navigator, QObject* parent = nullptr);
    ~RemoteServer() override;

    /// Starts both servers. Port 0 picks a free port. Binds to all IPv4
    /// interfaces by default so phones on the same Wi-Fi can connect.
    bool start(const QHostAddress& address = QHostAddress::AnyIPv4, quint16 httpPort = 0,
               quint16 webSocketPort = 0);
    void stop();

    bool isRunning() const;
    quint16 httpPort() const;
    quint16 webSocketPort() const;
    int clientCount() const;

    /// URLs an audience member could open, one per usable network address.
    QList<QUrl> viewerUrls() const;

signals:
    void clientCountChanged(int count);

private:
    void onNewConnection();
    void publishState();

    QPointer<core::SlideNavigator> m_navigator;
    QWebSocketServer* m_webSocketServer = nullptr;
    QList<QWebSocket*> m_clients;

    std::unique_ptr<httplib::Server> m_http;
    std::thread m_httpThread;
    QHostAddress m_address;
    quint16 m_httpPort = 0;

    mutable std::mutex m_stateMutex;
    QByteArray m_stateJson; ///< guarded by m_stateMutex; read by the HTTP thread
};

} // namespace present::remote
