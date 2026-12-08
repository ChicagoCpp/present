#pragma once

#include "present/core/Slide.h"

#include <QObject>
#include <QPointer>
#include <QVariantList>
#include <QVariantMap>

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
    Q_PROPERTY(QString subtitle READ subtitle NOTIFY currentChanged)
    Q_PROPERTY(QString body READ body NOTIFY currentChanged)
    Q_PROPERTY(QString notes READ notes NOTIFY currentChanged)
    Q_PROPERTY(bool hasScreenCapture READ hasScreenCapture NOTIFY currentChanged)
    Q_PROPERTY(QString screenCaptureDescription READ screenCaptureDescription NOTIFY currentChanged)
    /// The live capture's placement in page fractions (see PageRect); null without one.
    Q_PROPERTY(QRectF screenCaptureBounds READ screenCaptureBounds NOTIFY currentChanged)
    Q_PROPERTY(bool hasVideo READ hasVideo NOTIFY currentChanged)
    /// The video's placement in page fractions (see PageRect); null without one.
    Q_PROPERTY(QRectF videoBounds READ videoBounds NOTIFY currentChanged)
    Q_PROPERTY(int codeCount READ codeCount NOTIFY currentChanged)
    /// Each code listing's placement in page fractions (QRectF), in order.
    Q_PROPERTY(QVariantList codeBounds READ codeBounds NOTIFY currentChanged)
    /// Position within the current slide's steps (see Steps.h): 0 is the slide
    /// as first shown, stepCount() is after its last step.
    Q_PROPERTY(int stepIndex READ stepIndex NOTIFY stepChanged)
    Q_PROPERTY(int stepCount READ stepCount NOTIFY stepChanged)
    /// The step number in effect (the author's numbering); 0 before the first step.
    Q_PROPERTY(int step READ step NOTIFY stepChanged)
    /// The current slide's template, ready to draw: see toVariant() in
    /// SlideTemplate.h. Placeholders are filled in for this slide and step.
    Q_PROPERTY(QVariantMap look READ look NOTIFY lookChanged)
    /// The current slide's bulleted lists, ready to draw, each a map:
    ///   bounds (page fractions; the template's body box by default),
    ///   style (as in look; the template's body style by default),
    ///   markers, markerColor, spacing, indent,
    ///   items: [{ text, step, level, transition: see toVariant(Transition) }]
    Q_PROPERTY(QVariantList bulletLists READ bulletLists NOTIFY lookChanged)
    /// The current slide's impact lists (ImpactList.h), each a map with
    ///   items: [{ x, y (its centre, page fractions), rotation (degrees),
    ///             scale, step, transition (toVariant(Transition), the kind
    ///             override applied), card (toVariant(ItemTemplate)) }]
    Q_PROPERTY(QVariantList impactLists READ impactLists NOTIFY lookChanged)
    /// The current slide's image displays (ImageDisplay.h), each a map:
    ///   bounds, fit, image (the picture at the current step; empty: none),
    ///   transition (how a new picture comes in), panel
    Q_PROPERTY(QVariantList imageDisplays READ imageDisplays NOTIFY lookChanged)
    /// The current slide's web pages, as toVariant(WebPage) gives them.
    Q_PROPERTY(QVariantList webPages READ webPages NOTIFY lookChanged)
    /// The current slide's PDF views at the current step, as toVariant(PdfView, step) gives them.
    Q_PROPERTY(QVariantList pdfViews READ pdfViews NOTIFY lookChanged)
    /// How the current slide comes on (Presentation::entranceTransitionFor()),
    /// as toVariant(Transition) gives it. Views play it when the presenter
    /// moves forward onto the slide.
    Q_PROPERTY(QVariantMap entranceTransition READ entranceTransition NOTIFY lookChanged)
    /// The chapter the current slide is in, and how far through it the
    /// current step is (Presentation::chapterAt()): number, count, title,
    /// color, firstSlide, lastSlide, position, positions, and fraction (0 to
    /// 1). Empty before the first chapter.
    Q_PROPERTY(QVariantMap chapter READ chapter NOTIFY lookChanged)
    /// The current chapter's index, as toVariant(ChapterIndexState) gives it
    /// (Presentation::chapterIndexAt()); empty if the chapter has none.
    Q_PROPERTY(QVariantMap chapterIndex READ chapterIndex NOTIFY lookChanged)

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
    QString subtitle() const;
    QString body() const;
    QString notes() const;
    bool hasScreenCapture() const;
    QString screenCaptureDescription() const;
    QRectF screenCaptureBounds() const;
    bool hasVideo() const;
    QRectF videoBounds() const;
    int codeCount() const;
    QVariantList codeBounds() const;
    int stepIndex() const;
    int stepCount() const;
    int step() const;
    QVariantMap look() const;
    QVariantList bulletLists() const;
    QVariantList impactLists() const;
    QVariantList imageDisplays() const;
    QVariantList webPages() const;
    QVariantList pdfViews() const;
    QVariantMap entranceTransition() const;
    QVariantMap chapter() const;
    QVariantMap chapterIndex() const;

public slots:
    /// Shows slide `index` from its start (step 0). Staying on the same slide
    /// keeps its step.
    void setCurrentIndex(int index);
    /// The next step of this slide, or else the next slide.
    void next();
    /// The previous step of this slide, or else the previous slide after its
    /// last step (as it looked when we left it).
    void previous();
    /// The next or previous slide from its start, skipping steps.
    void nextSlide();
    void previousSlide();
    void first();
    void last();
    /// Slide `index` at step index `stepIndex`, each clamped to what exists
    /// (e.g. to replay a recording from where it began).
    void goTo(int index, int stepIndex);

signals:
    /// Emitted when the current index changes or the current slide's content changes.
    void currentChanged();
    /// Emitted when stepIndex, stepCount or step may have changed.
    void stepChanged();
    /// Emitted when the presenter moves: to another slide or another step.
    /// Unlike currentChanged, not emitted when the slide is merely edited.
    void navigated();
    /// The current slide's look may have changed: another slide or step, an
    /// edit (to any slide: chapters and {count} span the deck), or a
    /// template, branding or chapter-colour change.
    void lookChanged();

private:
    int stepCountOf(int index) const;
    void onRowsInserted(int first, int last);
    void onRowsRemoved(int first, int last);
    void onModelReset();
    void onDataChanged(int first, int last);
    void clampAndNotify(int previousIndex, bool contentChanged = false);

    QPointer<Presentation> m_presentation;
    int m_index = -1;
    int m_stepIndex = 0;
};

} // namespace present::core
