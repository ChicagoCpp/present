#pragma once

#include "present/core/Slide.h"

#include <QObject>
#include <QPointer>

namespace present::core {

class Presentation;

/// Tracks which slide is "current" and exposes it as properties.
///
/// The editor, the full-screen slide show and the remote audience viewer all
/// bind to one SlideNavigator, which is what keeps them in sync. It also keeps
/// the current slide stable when slides are inserted or removed around it.
class SlideNavigator : public QObject {
    Q_OBJECT
    Q_PROPERTY(int currentIndex READ currentIndex WRITE setCurrentIndex NOTIFY currentChanged)
    Q_PROPERTY(int count READ count NOTIFY currentChanged)
    Q_PROPERTY(QString title READ title NOTIFY currentChanged)
    Q_PROPERTY(QString body READ body NOTIFY currentChanged)
    Q_PROPERTY(QString notes READ notes NOTIFY currentChanged)
    Q_PROPERTY(bool hasScreenCapture READ hasScreenCapture NOTIFY currentChanged)
    Q_PROPERTY(QString screenCaptureDescription READ screenCaptureDescription NOTIFY currentChanged)
    /// The live capture's placement in page fractions (see PageRect); null without one.
    Q_PROPERTY(QRectF screenCaptureBounds READ screenCaptureBounds NOTIFY currentChanged)
    Q_PROPERTY(bool hasVideo READ hasVideo NOTIFY currentChanged)
    /// The video's placement in page fractions (see PageRect); null without one.
    Q_PROPERTY(QRectF videoBounds READ videoBounds NOTIFY currentChanged)

public:
    explicit SlideNavigator(Presentation* presentation, QObject* parent = nullptr);

    Presentation* presentation() const;

    /// -1 when the presentation is empty.
    int currentIndex() const;
    int count() const;
    bool hasCurrent() const;

    /// The current slide, or an empty Slide when there is none.
    Slide currentSlide() const;
    QString title() const;
    QString body() const;
    QString notes() const;
    bool hasScreenCapture() const;
    QString screenCaptureDescription() const;
    QRectF screenCaptureBounds() const;
    bool hasVideo() const;
    QRectF videoBounds() const;

public slots:
    void setCurrentIndex(int index);
    void next();
    void previous();
    void first();
    void last();

signals:
    /// Emitted when the current index changes or the current slide's content changes.
    void currentChanged();

private:
    void onRowsInserted(int first, int last);
    void onRowsRemoved(int first, int last);
    void onModelReset();
    void onDataChanged(int first, int last);
    void clampAndNotify(int previousIndex, bool contentChanged = false);

    QPointer<Presentation> m_presentation;
    int m_index = -1;
};

} // namespace present::core
