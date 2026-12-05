#pragma once

#include <QByteArray>

namespace present::core {
class SlideNavigator;
} // namespace present::core

namespace present::remote {

/// Serialises what the *audience* may see of the current slide, as compact JSON:
///   {"index":0,"count":3,"title":"...","body":"...","capture":true,"captureVersion":7}
/// `capture` says the slide has a live-capture element; `captureVersion`
/// changes whenever a new still is available at /api/capture.jpg (0 = none yet).
/// Speaker notes are intentionally excluded.
QByteArray slideStateJson(const core::SlideNavigator& navigator, int captureVersion = 0);

} // namespace present::remote
