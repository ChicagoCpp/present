#include "present/remote/ViewerPage.h"

namespace present::remote {

namespace {

// Kept inline so the binary is self-contained. When this grows, move it to a
// Qt resource (.qrc) or a real front-end build.
constexpr const char* kTemplate = R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>present: live slides</title>
<style>
  :root { color-scheme: light dark; font-family: system-ui, sans-serif; }
  body { margin: 0; min-height: 100vh; display: grid; place-items: center; background: #202124; }
  .slide { box-sizing: border-box; width: min(96vw, calc(96vh * 16 / 9)); aspect-ratio: 16 / 9;
           background: #fff; color: #1a1a1a; padding: 5%; border-radius: 8px; position: relative;
           display: flex; flex-direction: column; gap: 4%; overflow: hidden; }
  h1 { margin: 0; font-size: clamp(1.2rem, 5vw, 3.5rem); }
  p  { margin: 0; font-size: clamp(0.9rem, 2.6vw, 1.8rem); white-space: pre-wrap; }
  .meta { position: absolute; right: 3%; bottom: 3%; color: #777; font-size: clamp(0.7rem, 1.6vw, 1rem); }
  .status { position: fixed; top: 8px; left: 8px; color: #aaa; font-size: 0.8rem; }
</style>
</head>
<body>
<div class="status" id="status">connecting...</div>
<div class="slide"><h1 id="title">Waiting for the presenter...</h1><p id="body"></p><div class="meta" id="meta"></div></div>
<script>
  const WS_PORT = @WS_PORT@;
  const $ = (id) => document.getElementById(id);
  function render(s) {
    // textContent (not innerHTML): slide text is untrusted as far as the browser is concerned.
    $("title").textContent = s.title || "";
    $("body").textContent = s.body || "";
    $("meta").textContent = s.count > 0 ? `${s.index + 1} / ${s.count}` : "";
  }
  function connect() {
    const ws = new WebSocket(`ws://${location.hostname}:${WS_PORT}`);
    ws.onopen = () => { $("status").textContent = "live"; };
    ws.onmessage = (e) => render(JSON.parse(e.data));
    ws.onclose = () => { $("status").textContent = "reconnecting..."; setTimeout(connect, 1000); };
  }
  fetch("/api/state").then((r) => r.json()).then(render).catch(() => {});
  connect();
</script>
</body>
</html>
)HTML";

} // namespace

QByteArray viewerPageHtml(quint16 webSocketPort) {
    QByteArray html(kTemplate);
    html.replace("@WS_PORT@", QByteArray::number(webSocketPort));
    return html;
}

} // namespace present::remote
