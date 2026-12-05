#include "present/remote/SlideState.h"

#include "present/core/SlideNavigator.h"

#include <QJsonDocument>
#include <QJsonObject>

namespace present::remote {

QByteArray slideStateJson(const core::SlideNavigator& navigator, int captureVersion) {
    const core::Slide slide = navigator.currentSlide();
    const QJsonObject obj{
        {"index", navigator.currentIndex()},
        {"count", navigator.count()},
        {"title", slide.title},
        {"body", slide.body},
        {"capture", slide.screenCapture.has_value()},
        {"captureVersion", slide.screenCapture ? captureVersion : 0},
    };
    return QJsonDocument(obj).toJson(QJsonDocument::Compact);
}

} // namespace present::remote
