#pragma once

#include "present/core/ScreenCapture.h"

#include <QString>
#include <QUrl>

#include <optional>
#include <utility>

namespace present::core {


    /// A video played on the slide: a local file or a direct media URL (.mp4,
    /// .webm, an HLS .m3u8 stream, ...). Pages such as a YouTube watch URL are
    /// not media and won't play.
    struct Video {
        /// Default placement: the same spot as a live capture's, right of the body text.
        static constexpr PageRect kDefaultBounds = ScreenCapture::kDefaultBounds;

        QUrl location;
        PageRect bounds = kDefaultBounds; ///< where the video sits on the slide
        bool autoplay = false; ///< start playing when the slide is shown
        bool loop = false;     ///< restart at the end instead of stopping

        friend bool operator==(const Video&, const Video&) = default;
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
        std::optional<Video> video{}; ///< video clip, if the slide has one

        friend bool operator==(const Slide&, const Slide&) = default;
    };

} // namespace present::core
