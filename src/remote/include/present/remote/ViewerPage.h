#pragma once

#include <QByteArray>
#include <QtGlobal>

namespace present::remote {

/// The self-contained HTML/JS page served to audience browsers. It connects to
/// the WebSocket server on `webSocketPort` (same host it was loaded from) and
/// re-renders whenever the presenter changes slides.
QByteArray viewerPageHtml(quint16 webSocketPort);

} // namespace present::remote
