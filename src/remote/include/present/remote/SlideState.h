#pragma once

#include <QByteArray>

namespace present::core {
class SlideNavigator;
} // namespace present::core

namespace present::remote {

/// Serialises what the *audience* may see of the current slide, as compact JSON:
///   {"index":0,"count":3,"title":"...","body":"..."}
/// Speaker notes are intentionally excluded.
QByteArray slideStateJson(const core::SlideNavigator& navigator);

} // namespace present::remote
