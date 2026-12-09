#pragma once

#include "present/core/BulletList.h"
#include "present/core/Chapter.h"
#include "present/core/ImageDisplay.h"
#include "present/core/ImpactList.h"
#include "present/core/PdfView.h"
#include "present/core/ScreenCapture.h"
#include "present/core/SourceCode.h"
#include "present/core/Transition.h"
#include "present/core/WebPage.h"

#include <QString>
#include <QUrl>

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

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
        /// Where playback starts, in seconds from the beginning. Clamped to the
        /// video's length once that is known (see startPositionMs()).
        double startSeconds = 0.0;

        /// startSeconds in milliseconds, clamped to [0, durationMs] (NaN gives 0).
        /// An unknown duration (<= 0) clamps only below.
        qint64 startPositionMs(qint64 durationMs) const {
            if (std::isnan(startSeconds) || startSeconds <= 0.0) {
                return 0;
            }
            double const wanted = std::round(startSeconds * 1000.0);
            if (durationMs <= 0) {
                return wanted >= double(std::numeric_limits<qint64>::max())
                           ? std::numeric_limits<qint64>::max()
                           : qint64(wanted);
            }
            return wanted >= double(durationMs) ? durationMs : qint64(wanted);
        }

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
    /// One slide's content. Deliberately a plain value type: easy to copy, compare and test.
    struct Slide {
        /// Set: this slide starts a chapter, which runs until the next slide
        /// that starts one (see Chapter.h). Unset, or the same title as the
        /// chapter before: it continues that chapter, if any.
        std::optional<Chapter> chapter{};
        /// How the slide comes on when the presenter moves forward to it: fade
        /// or slide in from an edge, over the slide before. None: the
        /// template's (SlideTemplate::transition; see
        /// Presentation::entranceTransitionFor()).
        std::optional<Transition> entranceTransition{};
        /// The key of the deck's template this slide uses (Presentation::templates());
        /// empty, or a key the deck doesn't have: the deck's default template.
        QString templateKey{};
        /// Replaces the template's background for this slide alone: its colour,
        /// gradient and image. Unset: the template's. Set from Scheme through
        /// present-slide-background-color!, and from a deck's own code.
        std::optional<Background> background{};
        QString title{};
        /// The slide's entry in its chapter's index (ChapterIndex in
        /// Chapter.h). Unset: its title; empty: left out of the index.
        std::optional<QString> indexLabel{};
        QString subtitle{};
        QString body{};
        QString notes{}; ///< Speaker notes: shown to the presenter, never to the audience.
        std::optional<ScreenCapture> screenCapture{}; ///< live desktop mirror, if the slide has one
        std::optional<Video> video{}; ///< video clip, if the slide has one
        std::vector<SourceCode> code{}; ///< source code listings, in drawing order
        std::vector<BulletList> bullets{}; ///< bulleted lists, in drawing order
        std::vector<ImpactList> impacts{}; ///< impact lists (ImpactList.h), drawn after bullets
        /// Boxes showing the latest revealed bullet's picture (ImageDisplay.h).
        std::vector<ImageDisplay> imageDisplays{};
        /// Live web pages (WebPage.h), e.g. a Compiler Explorer link.
        std::vector<WebPage> webPages{};
        /// PDF documents, a page or part of one per step (PdfView.h).
        std::vector<PdfView> pdfViews{};

        /// The slide's steps (see Steps.h): every step number its elements
        /// use, ascending, without duplicates and without 0 (the initial state).
        std::vector<int> steps() const {
            std::vector<int> result;
            for (const SourceCode& listing : code) {
                for (const CodeHighlight& highlight : listing.highlights) {
                    if (highlight.step > 0) {
                        result.push_back(highlight.step);
                    }
                }
            }
            for (const BulletList& list : bullets) {
                for (const Bullet& bullet : list.items) {
                    if (bullet.step > 0) {
                        result.push_back(bullet.step);
                    }
                }
            }
            for (const ImpactList& list : impacts) {
                for (const ImpactItem& item : list.items) {
                    if (item.step > 0) {
                        result.push_back(item.step);
                    }
                }
            }
            for (const PdfView& view : pdfViews) {
                for (const PdfPage& page : view.pages) {
                    if (page.step > 0) {
                        result.push_back(page.step);
                    }
                }
            }
            std::sort(result.begin(), result.end());
            result.erase(std::unique(result.begin(), result.end()), result.end());
            return result;
        }

        friend bool operator==(const Slide&, const Slide&) = default;
    };

} // namespace present::core
