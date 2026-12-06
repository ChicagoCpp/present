#include "present/core/SlideNavigator.h"

#include "present/core/Presentation.h"

#include <algorithm>

namespace present::core {

SlideNavigator::SlideNavigator(Presentation* presentation, QObject* parent)
    : QObject(parent)
    , m_presentation(presentation) {
    Q_ASSERT(presentation);
    m_index = presentation->count() > 0 ? 0 : -1;

    connect(presentation, &QAbstractItemModel::rowsInserted, this,
            [this](const QModelIndex&, int first, int last) { onRowsInserted(first, last); });
    connect(presentation, &QAbstractItemModel::rowsRemoved, this,
            [this](const QModelIndex&, int first, int last) { onRowsRemoved(first, last); });
    connect(presentation, &QAbstractItemModel::modelReset, this, &SlideNavigator::onModelReset);
    connect(presentation, &QAbstractItemModel::dataChanged, this,
            [this](const QModelIndex& topLeft, const QModelIndex& bottomRight) {
                onDataChanged(topLeft.row(), bottomRight.row());
            });
}

Presentation* SlideNavigator::presentation() const {
    return m_presentation;
}

int SlideNavigator::currentIndex() const {
    return m_index;
}

int SlideNavigator::count() const {
    return m_presentation ? m_presentation->count() : 0;
}

bool SlideNavigator::hasCurrent() const {
    return m_presentation && m_presentation->isValidIndex(m_index);
}

Slide SlideNavigator::currentSlide() const {
    return hasCurrent() ? m_presentation->slide(m_index) : Slide{};
}

QString SlideNavigator::title() const {
    return currentSlide().title;
}

QString SlideNavigator::body() const {
    return currentSlide().body;
}

QString SlideNavigator::notes() const {
    return currentSlide().notes;
}

bool SlideNavigator::hasScreenCapture() const {
    return currentSlide().screenCapture.has_value();
}

QString SlideNavigator::screenCaptureDescription() const {
    auto const capture = currentSlide().screenCapture;
    return capture ? describe(*capture) : QString();
}

QRectF SlideNavigator::screenCaptureBounds() const {
    auto const capture = currentSlide().screenCapture;
    return capture ? capture->bounds.toRectF() : QRectF();
}

bool SlideNavigator::hasVideo() const {
    return currentSlide().video.has_value();
}

QRectF SlideNavigator::videoBounds() const {
    auto const video = currentSlide().video;
    return video ? video->bounds.toRectF() : QRectF();
}

void SlideNavigator::setCurrentIndex(int index) {
    if (count() == 0) {
        return;
    }
    index = std::clamp(index, 0, count() - 1);
    if (index == m_index) {
        return;
    }
    m_index = index;
    emit currentChanged();
}

void SlideNavigator::next() {
    setCurrentIndex(m_index + 1);
}

void SlideNavigator::previous() {
    setCurrentIndex(m_index - 1);
}

void SlideNavigator::first() {
    setCurrentIndex(0);
}

void SlideNavigator::last() {
    setCurrentIndex(count() - 1);
}

void SlideNavigator::onRowsInserted(int first, int last) {
    const int previous = m_index;
    if (m_index < 0) {
        m_index = 0; // first slide(s) added to an empty deck
    } else if (first <= m_index) {
        m_index += last - first + 1; // keep pointing at the same slide
    }
    clampAndNotify(previous);
}

void SlideNavigator::onRowsRemoved(int first, int last) {
    const int previous = m_index;
    if (m_index > last) {
        m_index -= last - first + 1; // shift down to keep the same slide
    } else if (m_index >= first) {
        m_index = first; // current slide was removed: show the one that took its place
    }
    // If the current slide itself was removed, what we show changed even if the index did not.
    clampAndNotify(previous, /*contentChanged=*/previous >= first && previous <= last);
}

void SlideNavigator::onModelReset() {
    const int previous = m_index;
    m_index = 0;
    clampAndNotify(previous, /*contentChanged=*/true);
}

void SlideNavigator::onDataChanged(int first, int last) {
    if (m_index >= first && m_index <= last) {
        emit currentChanged();
    }
}

void SlideNavigator::clampAndNotify(int previousIndex, bool contentChanged) {
    m_index = count() == 0 ? -1 : std::clamp(m_index, 0, count() - 1);
    if (contentChanged || m_index != previousIndex) {
        emit currentChanged();
    }
}

} // namespace present::core
