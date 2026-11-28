#pragma once

#include <QString>

namespace present::core {

/// One slide's content. Deliberately a plain value type: easy to copy, compare and test.
struct Slide {
    QString title;
    QString body;
    QString notes; ///< Speaker notes: shown to the presenter, never to the audience.

    friend bool operator==(const Slide&, const Slide&) = default;
};

} // namespace present::core
