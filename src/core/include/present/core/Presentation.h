#pragma once

#include "present/core/ItemTemplate.h"
#include "present/core/Slide.h"
#include "present/core/SlideTemplate.h"

#include <QAbstractListModel>
#include <QList>
#include <QStringList>

#include <map>
#include <optional>

namespace present::core {

/// The document: an ordered list of slides, and the templates they use (a
/// dictionary from key to SlideTemplate; see SlideTemplate.h).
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

    /// The deck's templates by key. A new deck has one, "default", with the
    /// built-in look.
    const std::map<QString, SlideTemplate>& templates() const;
    QStringList templateKeys() const;
    /// Adds a template, or replaces the one with this key.
    void setTemplate(const QString& key, SlideTemplate slideTemplate);
    bool removeTemplate(const QString& key);
    /// The template for slides that don't name one, or name one the deck doesn't have.
    QString defaultTemplateKey() const;
    void setDefaultTemplateKey(const QString& key);
    /// The template slide uses: its own, else the default, else the built-in look.
    const SlideTemplate& templateFor(const Slide& slide) const;
    /// How `slide` comes on: its own transition, else its template's.
    Transition entranceTransitionFor(const Slide& slide) const;

    /// The deck's item templates by key: the look of one item of an element,
    /// such as a "comment" card in an impact list (see ItemTemplate.h).
    const std::map<QString, ItemTemplate>& itemTemplates() const;
    /// Adds an item template, or replaces the one with this key (emits
    /// templatesChanged).
    void setItemTemplate(const QString& key, ItemTemplate itemTemplate);
    /// The item template with `key`, else `fallbackKey`'s, else a plain card
    /// showing {text}.
    const ItemTemplate& itemTemplateFor(const QString& key, const QString& fallbackKey = {}) const;

    /// The deck's logo and sponsors, placed by templates' Logo and Sponsors
    /// decorations (see Branding.h).
    const Branding& branding() const;
    void setBranding(Branding branding);

    /// The chapter slide `row` is in, and how far through it step index
    /// `stepIndex` of that slide is (see Chapter.h); nothing if the slide is
    /// before the first chapter, or isn't in the deck. A step index past the
    /// slide's last step counts as its last.
    std::optional<ChapterProgress> chapterAt(int row, int stepIndex = 0) const;

    /// Whether slide `row` starts a chapter: it has a Chapter, and isn't
    /// continuing one of the same (non-empty) title from the slides before.
    bool startsChapter(int row) const;

    /// The chapter index to show on slide `row` (see ChapterIndex in
    /// Chapter.h): its chapter's entries, which is this slide's, and whether
    /// this is the opening slide; nothing if its chapter has no index.
    std::optional<ChapterIndexState> chapterIndexAt(int row) const;
    /// Colours for chapters that don't set their own, by chapter number
    /// (round again after the last). defaultChapterColors() to begin with.
    QStringList chapterColors() const;
    void setChapterColors(QStringList colors);

signals:
    void countChanged();
    /// A template was added, changed or removed, or the default changed.
    void templatesChanged();
    void brandingChanged();
    void chapterColorsChanged();

private:
    QList<Slide> m_slides;
    std::map<QString, SlideTemplate> m_templates;
    std::map<QString, ItemTemplate> m_itemTemplates;
    QString m_defaultTemplateKey;
    Branding m_branding;
    QStringList m_chapterColors = defaultChapterColors();
};

} // namespace present::core
