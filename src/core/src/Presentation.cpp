#include "present/core/Presentation.h"

#include <algorithm>

namespace present::core {

Presentation::Presentation(QObject* parent)
    : QAbstractListModel(parent) {}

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

} // namespace present::core
