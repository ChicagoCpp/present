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
  .content { flex: 1; min-height: 0; }
  /* Placed by render() from captureBounds: fractions of the slide, as in the app. */
  .capture { position: absolute; box-sizing: border-box; display: none; align-items: center; justify-content: center;
             background: #eef0f3; border: 2px solid #c5cad3; color: #6b7280; overflow: hidden;
             font-size: clamp(0.7rem, 1.6vw, 1rem); }
  .capture.on { display: flex; }
  .capture img { max-width: 100%; max-height: 100%; object-fit: contain; }
</style>
</head>
<body>
<div class="status" id="status">connecting...</div>
<div class="slide"><h1 id="title">Waiting for the presenter...</h1>
  <div class="content"><p id="body"></p><div class="capture" id="capture"><span id="captureText">Live capture</span><img id="captureImg" alt="" hidden></div></div>
  <div class="meta" id="meta"></div></div>
<script>
  const WS_PORT = @WS_PORT@;
  const $ = (id) => document.getElementById(id);
  function render(s) {
    // textContent (not innerHTML): slide text is untrusted as far as the browser is concerned.
    $("title").textContent = s.title || "";
    $("body").textContent = s.body || "";
    $("meta").textContent = s.count > 0 ? `${s.index + 1} / ${s.count}` : "";
    // Live capture: the presenter's app publishes a still on slide load and
    // then once a second; captureVersion changes each time.
    $("capture").classList.toggle("on", !!s.capture);
    const pct = (f) => `${f * 100}%`;
    const b = s.capture && s.captureBounds;
    if (b) {
      Object.assign($("capture").style,
                    { left: pct(b.x), top: pct(b.y), width: pct(b.width), height: pct(b.height) });
    }
    // Body text stops short of the capture's left edge. Its box starts at the
    // slide's 5% padding and spans the 90% content width, hence the arithmetic.
    $("body").style.maxWidth = b ? pct(Math.max(0, (b.x - 0.035 - 0.05) / 0.9)) : "";
    const img = $("captureImg");
    const hasImage = s.capture && s.captureVersion > 0;
    if (hasImage && img.dataset.version !== String(s.captureVersion)) {
      img.dataset.version = String(s.captureVersion);
      img.src = `/api/capture.jpg?v=${s.captureVersion}`;
    }
    img.hidden = !hasImage;
    $("captureText").hidden = hasImage;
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
