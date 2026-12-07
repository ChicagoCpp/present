#include "present/core/Presentation.h"

#include <algorithm>

namespace present::core {

Presentation::Presentation(QObject* parent)
    : QAbstractListModel(parent)
    , m_templates{{QStringLiteral("default"), SlideTemplate{}}}
    , m_defaultTemplateKey(QStringLiteral("default")) {}

int Presentation::rowCount(const QModelIndex& parent) const {
    // List models have no children: only the invisible root has rows.
    return parent.isValid() ? 0 : count();
}

QVariant Presentation::data(const QModelIndex& index, int role) const {
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid)) {
        return {};
    }
    const Slide& s = m_slides.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
    case Qt::EditRole:
    case TitleRole:
        return s.title;
    case BodyRole:
        return s.body;
    case NotesRole:
        return s.notes;
    default:
        return {};
    }
}

bool Presentation::setData(const QModelIndex& index, const QVariant& value, int role) {
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid)) {
        return false;
    }
    Slide s = m_slides.at(index.row());
    switch (role) {
    case Qt::EditRole:
    case TitleRole:
        s.title = value.toString();
        break;
    case BodyRole:
        s.body = value.toString();
        break;
    case NotesRole:
        s.notes = value.toString();
        break;
    default:
        return false;
    }
    return setSlide(index.row(), std::move(s));
}

Qt::ItemFlags Presentation::flags(const QModelIndex& index) const {
    const auto base = QAbstractListModel::flags(index);
    return index.isValid() ? base | Qt::ItemIsEditable : base;
}

QHash<int, QByteArray> Presentation::roleNames() const {
    return {
        {TitleRole, "title"},
        {BodyRole, "body"},
        {NotesRole, "notes"},
    };
}

int Presentation::count() const {
    return static_cast<int>(m_slides.size());
}

bool Presentation::isValidIndex(int row) const {
    return row >= 0 && row < count();
}

const Slide& Presentation::slide(int row) const {
    Q_ASSERT(isValidIndex(row));
    return m_slides.at(row);
}

void Presentation::appendSlide(Slide newSlide) {
    insertSlide(count(), std::move(newSlide));
}

void Presentation::insertSlide(int row, Slide newSlide) {
    row = std::clamp(row, 0, count());
    beginInsertRows({}, row, row);
    m_slides.insert(row, std::move(newSlide));
    endInsertRows();
    emit countChanged();
}

bool Presentation::removeSlide(int row) {
    if (!isValidIndex(row)) {
        return false;
    }
    beginRemoveRows({}, row, row);
    m_slides.removeAt(row);
    endRemoveRows();
    emit countChanged();
    return true;
}

bool Presentation::setSlide(int row, Slide newSlide) {
    if (!isValidIndex(row)) {
        return false;
    }
    if (m_slides.at(row) == newSlide) {
        return true; // no-op: don't emit, avoids feedback loops with editors
    }
    m_slides[row] = std::move(newSlide);
    const QModelIndex mi = this->index(row);
    emit dataChanged(mi, mi);
    return true;
}

const std::map<QString, SlideTemplate>& Presentation::templates() const {
    return m_templates;
}

QStringList Presentation::templateKeys() const {
    QStringList keys;
    for (const auto& entry : m_templates) {
        keys << entry.first;
    }
    return keys;
}

void Presentation::setTemplate(const QString& key, SlideTemplate slideTemplate) {
    auto it = m_templates.find(key);
    if (it != m_templates.end() && it->second == slideTemplate) {
        return;
    }
    m_templates[key] = std::move(slideTemplate);
    emit templatesChanged();
}

bool Presentation::removeTemplate(const QString& key) {
    if (m_templates.erase(key) == 0) {
        return false;
    }
    emit templatesChanged();
    return true;
}

QString Presentation::defaultTemplateKey() const {
    return m_defaultTemplateKey;
}

void Presentation::setDefaultTemplateKey(const QString& key) {
    if (key != m_defaultTemplateKey) {
        m_defaultTemplateKey = key;
        emit templatesChanged();
    }
}

const SlideTemplate& Presentation::templateFor(const Slide& slide) const {
    static const SlideTemplate builtIn;
    for (const QString& key : {slide.templateKey, m_defaultTemplateKey}) {
        if (auto it = m_templates.find(key); it != m_templates.end()) {
            return it->second;
        }
    }
    return builtIn;
}

Transition Presentation::entranceTransitionFor(const Slide& slide) const {
    return slide.entranceTransition.value_or(templateFor(slide).transition);
}

const std::map<QString, ItemTemplate>& Presentation::itemTemplates() const {
    return m_itemTemplates;
}

void Presentation::setItemTemplate(const QString& key, ItemTemplate itemTemplate) {
    auto it = m_itemTemplates.find(key);
    if (it != m_itemTemplates.end() && it->second == itemTemplate) {
        return;
    }
    m_itemTemplates[key] = std::move(itemTemplate);
    emit templatesChanged();
}

const ItemTemplate& Presentation::itemTemplateFor(const QString& key, const QString& fallbackKey) const {
    // A plain white card with the item's text, for items whose template
    // isn't in the deck.
    static const ItemTemplate builtIn = [] {
        ItemTemplate plain;
        plain.parts = {Label{
            .text = QStringLiteral("{text}"),
            .bounds = {.x = 0.06, .y = 0.1, .width = 0.88, .height = 0.8},
            .style = {.size = 40.0, .color = QStringLiteral("#1f2937"), .verticalAlign = VAlign::Center},
        }};
        return plain;
    }();
    for (const QString& candidate : {key, fallbackKey}) {
        if (auto it = m_itemTemplates.find(candidate); it != m_itemTemplates.end()) {
            return it->second;
        }
    }
    return builtIn;
}

const Branding& Presentation::branding() const {
    return m_branding;
}

void Presentation::setBranding(Branding branding) {
    if (branding == m_branding) {
        return;
    }
    m_branding = std::move(branding);
    emit brandingChanged();
}

std::optional<ChapterProgress> Presentation::chapterAt(int row, int stepIndex) const {
    if (!isValidIndex(row)) {
        return std::nullopt;
    }
    // The chapter's first slide: the nearest at or before `row` that starts one.
    int first = row;
    while (first >= 0 && !startsChapter(first)) {
        --first;
    }
    if (first < 0) {
        return std::nullopt;
    }
    int last = row;
    while (last + 1 < count() && !startsChapter(last + 1)) {
        ++last;
    }

    ChapterProgress progress;
    for (int i = 0; i <= first; ++i) {
        progress.number += startsChapter(i) ? 1 : 0;
    }
    progress.count = progress.number;
    for (int i = first + 1; i < count(); ++i) {
        progress.count += startsChapter(i) ? 1 : 0;
    }
    const Chapter& chapter = *m_slides.at(first).chapter;
    progress.title = chapter.title;
    progress.color = !chapter.color.isEmpty() ? chapter.color
                     : m_chapterColors.isEmpty()
                         ? defaultChapterColors().front()
                         : m_chapterColors.at((progress.number - 1) % m_chapterColors.size());
    progress.firstSlide = first;
    progress.lastSlide = last;
    // Each slide is its steps plus the slide as first shown.
    for (int i = first; i <= last; ++i) {
        const int positions = int(m_slides.at(i).steps().size()) + 1;
        progress.positions += positions;
        if (i < row) {
            progress.position += positions;
        } else if (i == row) {
            progress.position += std::clamp(stepIndex, 0, positions - 1) + 1;
        }
    }
    return progress;
}

bool Presentation::startsChapter(int row) const {
    if (!isValidIndex(row) || !m_slides.at(row).chapter) {
        return false;
    }
    const QString& title = m_slides.at(row).chapter->title;
    if (title.isEmpty()) {
        return true; // untitled: always a chapter of its own
    }
    // The chapter in effect just before: the nearest slide before that has one.
    for (int i = row - 1; i >= 0; --i) {
        if (m_slides.at(i).chapter) {
            return m_slides.at(i).chapter->title != title;
        }
    }
    return true;
}

std::optional<ChapterIndexState> Presentation::chapterIndexAt(int row) const {
    const std::optional<ChapterProgress> chapter = chapterAt(row);
    if (!chapter) {
        return std::nullopt;
    }
    const Slide& opening = m_slides.at(chapter->firstSlide);
    if (!opening.chapter || !opening.chapter->index) {
        return std::nullopt;
    }
    ChapterIndexState state;
    state.look = *opening.chapter->index;
    state.chapterNumber = chapter->number;
    state.color = chapter->color;
    state.opening = row == chapter->firstSlide;
    for (int i = chapter->firstSlide; i <= chapter->lastSlide; ++i) {
        if (i == chapter->firstSlide && !state.look.listsOpeningSlide) {
            continue;
        }
        const Slide& slide = m_slides.at(i);
        const QString label = slide.indexLabel.value_or(slide.title);
        if (label.isEmpty()) {
            continue; // left out on purpose, or nothing to call it
        }
        if (i == row) {
            state.current = int(state.entries.size());
        }
        state.entries.push_back({.slide = i, .label = label});
    }
    return state;
}

QStringList Presentation::chapterColors() const {
    return m_chapterColors;
}

void Presentation::setChapterColors(QStringList colors) {
    if (colors == m_chapterColors) {
        return;
    }
    m_chapterColors = std::move(colors);
    emit chapterColorsChanged();
}

} // namespace present::core
