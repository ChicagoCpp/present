#pragma once

#include "present/core/Slide.h"

#include <QAbstractListModel>
#include <QList>

namespace present::core {

/// The document: an ordered list of slides.
///
/// It is a Qt item model so that Widgets views (the slide list) and QML can
/// both observe it and update automatically when it changes.
class Presentation : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Role {
        TitleRole = Qt::UserRole + 1,
        BodyRole,
        NotesRole,
    };
    Q_ENUM(Role)

    explicit Presentation(QObject* parent = nullptr);

    // QAbstractListModel
    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    bool setData(const QModelIndex& index, const QVariant& value, int role = Qt::EditRole) override;
    Qt::ItemFlags flags(const QModelIndex& index) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const;
    bool isValidIndex(int row) const;

    /// Precondition: isValidIndex(row).
    const Slide& slide(int row) const;

    void appendSlide(Slide newSlide);
    /// Inserts before `row`; a row of count() appends. Out-of-range rows are clamped.
    void insertSlide(int row, Slide newSlide);
    bool removeSlide(int row);
    bool setSlide(int row, Slide newSlide);

signals:
    void countChanged();

private:
    QList<Slide> m_slides;
};

} // namespace present::core
