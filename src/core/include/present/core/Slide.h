#pragma once

#include "present/core/ScreenCapture.h"

#include <QString>
#include <QUrl>

#include <optional>
#include <utility>

namespace present::core {


    struct Video {
        QUrl location;
    };

    struct Rectangle {
        std::pair<double, double> position;
        std::pair<double, double> sz;
    };
    
    struct Ellipse {

    };
    struct Image {
        QUrl location;
    };
    struct SourceCodeReference {
        QUrl location;

    };

    struct Transition {
        friend bool operator==(const Transition&, const Transition&) = default;
    };
    /// One slide's content. Deliberately a plain value type: easy to copy, compare and test.
    struct Slide {
        Transition entranceTransition{};
        QString title{};
        QString subtitle{};
        QString body{};
        QString notes{}; ///< Speaker notes: shown to the presenter, never to the audience.
        std::optional<ScreenCapture> screenCapture{}; ///< live desktop mirror, if the slide has one

        friend bool operator==(const Slide&, const Slide&) = default;
    };

} // namespace present::core
