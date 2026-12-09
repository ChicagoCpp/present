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
    connect(presentation, &Presentation::templatesChanged, this, &SlideNavigator::lookChanged);
    connect(presentation, &Presentation::brandingChanged, this, &SlideNavigator::lookChanged);
    connect(presentation, &Presentation::chapterColorsChanged, this, &SlideNavigator::lookChanged);
    // The current slide's chapter, its progress and {count} depend on other
    // slides too: one added, removed or edited anywhere can change them.
    connect(presentation, &QAbstractItemModel::rowsInserted, this, &SlideNavigator::lookChanged);
    connect(presentation, &QAbstractItemModel::rowsRemoved, this, &SlideNavigator::lookChanged);
    connect(presentation, &QAbstractItemModel::dataChanged, this, &SlideNavigator::lookChanged);
    // The look's placeholders show the slide and step.
    connect(this, &SlideNavigator::currentChanged, this, &SlideNavigator::lookChanged);
    connect(this, &SlideNavigator::stepChanged, this, &SlideNavigator::lookChanged);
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

QString SlideNavigator::subtitle() const {
    return currentSlide().subtitle;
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

int SlideNavigator::codeCount() const {
    return int(currentSlide().code.size());
}

QVariantList SlideNavigator::codeBounds() const {
    QVariantList bounds;
    for (const SourceCode& listing : currentSlide().code) {
        bounds.append(listing.bounds.toRectF());
    }
    return bounds;
}

int SlideNavigator::stepIndex() const {
    return m_stepIndex;
}

int SlideNavigator::stepCount() const {
    return stepCountOf(m_index);
}

int SlideNavigator::step() const {
    const std::vector<int> steps = currentSlide().steps();
    return m_stepIndex > 0 && m_stepIndex <= int(steps.size()) ? steps[size_t(m_stepIndex - 1)] : 0;
}

QVariantMap SlideNavigator::look() const {
    const Slide slide = currentSlide();
    const SlideTemplate fallback;
    const SlideTemplate& slideTemplate = m_presentation ? m_presentation->templateFor(slide) : fallback;
    const Branding branding = m_presentation ? m_presentation->branding() : Branding{};
    const auto chapter = m_presentation ? m_presentation->chapterAt(m_index, m_stepIndex) : std::nullopt;
    // A slide can set its own background (Slide::background), for a one-slide
    // change of colour from a Scheme command, say: the template decides
    // everything else and supplies the rest of the background (a gradient's
    // second colour, an image) unless the slide set that too.
    SlideTemplate lookTemplate = slideTemplate;
    if (slide.background)
    {
        lookTemplate.background = *slide.background;
    }
    return toVariant(lookTemplate,
                     {.slide = m_index + 1,
                      .count = count(),
                      .title = slide.title,
                      .stepIndex = m_stepIndex,
                      .stepCount = stepCount(),
                      .presenter = branding.presenter,
                      .chapter = chapter ? chapter->title : QString(),
                      .notice = branding.notice},
                     branding);
}

QVariantMap SlideNavigator::chapter() const {
    const auto chapter = m_presentation ? m_presentation->chapterAt(m_index, m_stepIndex) : std::nullopt;
    if (!chapter) {
        return {};
    }
    return {
        {QStringLiteral("number"), chapter->number},
        {QStringLiteral("count"), chapter->count},
        {QStringLiteral("title"), chapter->title},
        {QStringLiteral("color"), chapter->color},
        {QStringLiteral("firstSlide"), chapter->firstSlide},
        {QStringLiteral("lastSlide"), chapter->lastSlide},
        {QStringLiteral("position"), chapter->position},
        {QStringLiteral("positions"), chapter->positions},
        {QStringLiteral("fraction"), chapter->fraction()},
    };
}

QVariantMap SlideNavigator::chapterIndex() const {
    const auto state = m_presentation ? m_presentation->chapterIndexAt(m_index) : std::nullopt;
    if (!state) {
        return {};
    }
    return toVariant(*state, m_presentation->templateFor(currentSlide()).fontFamily);
}

QVariantMap SlideNavigator::entranceTransition() const {
    return toVariant(m_presentation ? m_presentation->entranceTransitionFor(currentSlide()) : Transition{});
}

QVariantList SlideNavigator::bulletLists() const {
    const Slide slide = currentSlide();
    const SlideTemplate fallback;
    const SlideTemplate& slideTemplate = m_presentation ? m_presentation->templateFor(slide) : fallback;
    QVariantList lists;
    for (const BulletList& list : slide.bullets) {
        QVariantList items;
        for (const Bullet& bullet : list.items) {
            items.append(QVariantMap{
                {QStringLiteral("text"), bullet.text},
                {QStringLiteral("step"), bullet.step},
                {QStringLiteral("level"), bullet.level},
                {QStringLiteral("transition"), toVariant(bullet.transition)},
            });
        }
        lists.append(QVariantMap{
            {QStringLiteral("bounds"), list.bounds.value_or(slideTemplate.body.bounds).toRectF()},
            {QStringLiteral("style"),
             toVariant(list.style.value_or(slideTemplate.body.style), slideTemplate.fontFamily)},
            {QStringLiteral("markers"), list.markers},
            {QStringLiteral("markerColor"), list.markerColor},
            {QStringLiteral("spacing"), list.spacing},
            {QStringLiteral("indent"), list.indent},
            {QStringLiteral("items"), items},
        });
    }
    return lists;
}

QVariantList SlideNavigator::impactLists() const {
    if (!m_presentation) {
        return {};
    }
    const Slide slide = currentSlide();
    const Branding branding = m_presentation->branding();
    QVariantList lists;
    for (const ImpactList& list : slide.impacts) {
        // Scattered in cells shaped like the list's items.
        const ItemTemplate& listLook = m_presentation->itemTemplateFor(list.templateKey);
        const double aspect = listLook.height > 0 ? listLook.width / listLook.height : 1.0;
        const std::vector<Placement> places = placements(list, aspect);
        QVariantList items;
        for (size_t i = 0; i < list.items.size(); ++i) {
            const ImpactItem& item = list.items[i];
            const ItemTemplate& look = m_presentation->itemTemplateFor(item.templateKey, list.templateKey);
            Transition transition = item.transition.value_or(look.transition);
            transition.kind = item.kind.value_or(transition.kind);
            items.append(QVariantMap{
                {QStringLiteral("x"), places[i].position.x()},
                {QStringLiteral("y"), places[i].position.y()},
                {QStringLiteral("rotation"), places[i].rotation},
                {QStringLiteral("scale"), item.scale * list.scale},
                {QStringLiteral("step"), item.step},
                {QStringLiteral("transition"), toVariant(transition)},
                {QStringLiteral("card"), toVariant(look, item.fields, branding)},
            });
        }
        lists.append(QVariantMap{{QStringLiteral("items"), items}});
    }
    return lists;
}

QVariantList SlideNavigator::imageDisplays() const {
    const Slide slide = currentSlide();
    const int current = step();
    QVariantList displays;
    for (const ImageDisplay& display : slide.imageDisplays) {
        displays.append(toVariant(display, slide.bullets, current));
    }
    return displays;
}

QVariantList SlideNavigator::webPages() const {
    QVariantList pages;
    for (const WebPage& page : currentSlide().webPages) {
        pages.append(toVariant(page));
    }
    return pages;
}

QVariantList SlideNavigator::pdfViews() const {
    const int current = step();
    QVariantList views;
    for (const PdfView& view : currentSlide().pdfViews) {
        views.append(toVariant(view, current));
    }
    return views;
}

int SlideNavigator::stepCountOf(int index) const {
    return m_presentation && m_presentation->isValidIndex(index)
               ? int(m_presentation->slide(index).steps().size())
               : 0;
}

void SlideNavigator::goTo(int index, int stepIndex) {
    if (count() == 0) {
        return;
    }
    index = std::clamp(index, 0, count() - 1);
    stepIndex = std::clamp(stepIndex, 0, stepCountOf(index));
    const bool slideMoved = index != m_index;
    const bool stepMoved = stepIndex != m_stepIndex;
    m_index = index;
    m_stepIndex = stepIndex;
    if (slideMoved) {
        emit currentChanged();
    }
    if (slideMoved || stepMoved) {
        emit stepChanged();
        emit navigated();
    }
}

void SlideNavigator::setCurrentIndex(int index) {
    if (count() == 0) {
        return;
    }
    index = std::clamp(index, 0, count() - 1);
    if (index == m_index) {
        return;
    }
    goTo(index, 0);
}

void SlideNavigator::next() {
    if (m_stepIndex < stepCount()) {
        goTo(m_index, m_stepIndex + 1);
    } else if (m_index + 1 < count()) {
        goTo(m_index + 1, 0);
    }
}

void SlideNavigator::previous() {
    if (m_stepIndex > 0) {
        goTo(m_index, m_stepIndex - 1);
    } else if (m_index > 0) {
        goTo(m_index - 1, stepCountOf(m_index - 1));
    }
}

void SlideNavigator::nextSlide() {
    if (m_index + 1 < count()) {
        goTo(m_index + 1, 0);
    }
}

void SlideNavigator::previousSlide() {
    if (m_index > 0) {
        goTo(m_index - 1, 0);
    }
}

void SlideNavigator::first() {
    goTo(0, 0);
}

void SlideNavigator::last() {
    goTo(count() - 1, 0);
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
        // An edit can add or remove steps: stay on the same step if it's still there.
        m_stepIndex = std::min(m_stepIndex, stepCount());
        emit currentChanged();
        emit stepChanged();
    }
}

void SlideNavigator::clampAndNotify(int previousIndex, bool contentChanged) {
    m_index = count() == 0 ? -1 : std::clamp(m_index, 0, count() - 1);
    // contentChanged: a different slide is showing, so start it from the top.
    // Otherwise the same slide only moved to another index; keep its step.
    const bool otherSlide = contentChanged || previousIndex < 0;
    m_stepIndex = otherSlide ? 0 : std::min(m_stepIndex, stepCount());
    if (contentChanged || m_index != previousIndex) {
        emit currentChanged();
        emit stepChanged();
        if (otherSlide) {
            emit navigated();
        }
    }
}

} // namespace present::core
