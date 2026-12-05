#include "present/remote/RemoteServer.h"

#include "present/core/SlideNavigator.h"
#include "present/remote/SlideState.h"
#include "present/remote/ViewerPage.h"

#include <QBuffer>
#include <QNetworkInterface>
#include <QWebSocket>
#include <QWebSocketServer>

#include <httplib.h>

#include <string>

namespace present::remote {

RemoteServer::RemoteServer(core::SlideNavigator* navigator, QObject* parent)
    : QObject(parent)
    , m_navigator(navigator) {
    Q_ASSERT(navigator);
    connect(navigator, &core::SlideNavigator::currentChanged, this, &RemoteServer::publishState);
}

RemoteServer::~RemoteServer() {
    stop();
}

bool RemoteServer::start(const QHostAddress& address, quint16 httpPort, quint16 webSocketPort) {
    stop();
    m_address = address;

    // 1. WebSocket server first: the viewer page needs to know its port.
    m_webSocketServer =
        new QWebSocketServer(QStringLiteral("present"), QWebSocketServer::NonSecureMode, this);
    if (!m_webSocketServer->listen(address, webSocketPort)) {
        qWarning("RemoteServer: WebSocket listen failed: %s",
                 qPrintable(m_webSocketServer->errorString()));
        stop();
        return false;
    }
    connect(m_webSocketServer, &QWebSocketServer::newConnection, this,
            &RemoteServer::onNewConnection);

    // 2. HTTP server on a background thread.
    publishState();
    m_http = std::make_unique<httplib::Server>();
    const std::string page = viewerPageHtml(m_webSocketServer->serverPort()).toStdString();
    m_http->Get("/", [page](const httplib::Request&, httplib::Response& res) {
        res.set_content(page, "text/html; charset=utf-8");
    });
    m_http->Get("/api/state", [this](const httplib::Request&, httplib::Response& res) {
        std::lock_guard lock(m_stateMutex);
        res.set_content(m_stateJson.toStdString(), "application/json");
    });
    m_http->Get("/api/capture.jpg", [this](const httplib::Request&, httplib::Response& res) {
        std::lock_guard lock(m_stateMutex);
        if (m_captureJpeg.isEmpty()) {
            res.status = 404;
            return;
        }
        res.set_header("Cache-Control", "no-store");
        res.set_content(m_captureJpeg.toStdString(), "image/jpeg");
    });

    const std::string host = address.toString().toStdString();
    if (httpPort == 0) {
        const int port = m_http->bind_to_any_port(host);
        m_httpPort = port > 0 ? static_cast<quint16>(port) : 0;
    } else if (m_http->bind_to_port(host, httpPort)) {
        m_httpPort = httpPort;
    }
    if (m_httpPort == 0) {
        qWarning("RemoteServer: HTTP bind to %s failed", host.c_str());
        stop();
        return false;
    }
    m_httpThread = std::thread([server = m_http.get()] { server->listen_after_bind(); });
    m_http->wait_until_ready(); // so an immediate stop() can't race the listen loop
    return true;
}

void RemoteServer::stop() {
    if (m_http) {
        m_http->stop();
        if (m_httpThread.joinable()) {
            m_httpThread.join();
        }
        m_http.reset();
    }
    m_httpPort = 0;

    for (QWebSocket* client : std::as_const(m_clients)) {
        client->disconnect(this);
        client->close();
        client->deleteLater();
    }
    const bool hadClients = !m_clients.isEmpty();
    m_clients.clear();
    if (hadClients) {
        emit clientCountChanged(0);
    }

    if (m_webSocketServer) {
        m_webSocketServer->close();
        m_webSocketServer->deleteLater();
        m_webSocketServer = nullptr;
    }
}

bool RemoteServer::isRunning() const {
    return m_http != nullptr;
}

quint16 RemoteServer::httpPort() const {
    return m_httpPort;
}

quint16 RemoteServer::webSocketPort() const {
    return m_webSocketServer ? m_webSocketServer->serverPort() : 0;
}

int RemoteServer::clientCount() const {
    return static_cast<int>(m_clients.size());
}

QList<QUrl> RemoteServer::viewerUrls() const {
    QList<QUrl> urls;
    if (!isRunning()) {
        return urls;
    }
    auto add = [&](const QHostAddress& host) {
        QUrl url;
        url.setScheme(QStringLiteral("http"));
        url.setHost(host.toString());
        url.setPort(m_httpPort);
        url.setPath(QStringLiteral("/"));
        urls.append(url);
    };
    if (m_address == QHostAddress::AnyIPv4 || m_address == QHostAddress::Any) {
        for (const QHostAddress& host : QNetworkInterface::allAddresses()) {
            if (host.protocol() == QAbstractSocket::IPv4Protocol && !host.isLoopback()) {
                add(host);
            }
        }
    }
    if (urls.isEmpty()) {
        add(m_address == QHostAddress::AnyIPv4 ? QHostAddress(QHostAddress::LocalHost) : m_address);
    }
    return urls;
}

void RemoteServer::onNewConnection() {
    while (QWebSocket* client = m_webSocketServer->nextPendingConnection()) {
        m_clients.append(client);
        connect(client, &QWebSocket::disconnected, this, [this, client] {
            m_clients.removeAll(client);
            client->deleteLater();
            emit clientCountChanged(clientCount());
        });
        std::lock_guard lock(m_stateMutex);
        client->sendTextMessage(QString::fromUtf8(m_stateJson));
    }
    emit clientCountChanged(clientCount());
}

void RemoteServer::publishState() {
    if (!m_navigator) {
        return;
    }
    const QByteArray json = slideStateJson(*m_navigator, captureVersion());
    {
        std::lock_guard lock(m_stateMutex);
        m_stateJson = json;
    }
    const QString message = QString::fromUtf8(json);
    for (QWebSocket* client : std::as_const(m_clients)) {
        client->sendTextMessage(message);
    }
}

void RemoteServer::setCaptureImage(const QImage& image) {
    QByteArray jpeg;
    if (!image.isNull()) {
        // Phones don't need more than this; keeps each update small.
        const QImage scaled =
            image.width() > 1280 ? image.scaledToWidth(1280, Qt::SmoothTransformation) : image;
        QBuffer buffer(&jpeg);
        buffer.open(QIODevice::WriteOnly);
        if (!scaled.save(&buffer, "JPEG", 80)) {
            qWarning("RemoteServer: JPEG encoding failed (is the qjpeg plugin available?)");
            jpeg.clear();
        }
    }
    {
        std::lock_guard lock(m_stateMutex);
        if (jpeg.isEmpty() && m_captureJpeg.isEmpty()) {
            return; // nothing shown before or now: no need to notify viewers
        }
        m_captureJpeg = jpeg;
        ++m_captureVersion;
    }
    publishState();
}

int RemoteServer::captureVersion() const {
    std::lock_guard lock(m_stateMutex);
    return m_captureJpeg.isEmpty() ? 0 : m_captureVersion;
}

} // namespace present::remote
