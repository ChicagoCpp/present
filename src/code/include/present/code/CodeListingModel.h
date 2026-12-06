#pragma once

#include "present/core/LineRange.h"
#include "present/core/SourceCode.h"
#include "present/core/SyntaxHighlighter.h"

#include <QObject>
#include <QPointer>
#include <QRectF>
#include <QStringList>
#include <QVariantList>

#include <vector>

namespace present::core
{
	class SlideNavigator;
} // namespace present::core

namespace present::code
{
	class CodeLoader;

	/// What a QML code view shows for one code listing of the current slide:
	/// the rows to draw (highlighted for the current step, with hidden sections
	/// folded), and the listing's options.
	///
	/// Sections the presenter opens close again on any navigation (slide or
	/// step). Toggling line numbers or the file name changes the slide itself.
	class CodeListingModel : public QObject
	{
		Q_OBJECT
		// Set from QML.
		Q_PROPERTY(QObject* navigator READ navigator WRITE setNavigator NOTIFY inputsChanged)
		Q_PROPERTY(QObject* loader READ loader WRITE setLoader NOTIFY inputsChanged)
		Q_PROPERTY(int elementIndex READ elementIndex WRITE setElementIndex NOTIFY inputsChanged)

		/// Whether the current slide has a listing at elementIndex.
		Q_PROPERTY(bool exists READ exists NOTIFY changed)
		/// Placement in page fractions.
		Q_PROPERTY(QRectF bounds READ bounds NOTIFY changed)
		Q_PROPERTY(QString fileName READ fileName NOTIFY changed)
		Q_PROPERTY(QString language READ language NOTIFY changed)
		Q_PROPERTY(bool showFileName READ showFileName NOTIFY changed)
		Q_PROPERTY(bool showLineNumbers READ showLineNumbers NOTIFY changed)
		Q_PROPERTY(QString fontFamily READ fontFamily NOTIFY changed)
		Q_PROPERTY(double maxFontSize READ maxFontSize NOTIFY changed)
		Q_PROPERTY(double minFontSize READ minFontSize NOTIFY changed)
		/// Loading or error text to show instead of code; empty when there's code.
		Q_PROPERTY(QString status READ status NOTIFY changed)
		/// The rows to draw, each a map:
		///   kind: "line" | "bar"
		///   line rows: number (source line), html, highlighted
		///   bar rows: section, first, last, count, expanded
		Q_PROPERTY(QVariantList rows READ rows NOTIFY rowsChanged)
		/// Characters in the longest line shown (for sizing the font).
		Q_PROPERTY(int columns READ columns NOTIFY rowsChanged)
		/// Digits in the largest line number of the source.
		Q_PROPERTY(int lineNumberDigits READ lineNumberDigits NOTIFY changed)
		Q_PROPERTY(bool hasHiddenSections READ hasHiddenSections NOTIFY changed)
		Q_PROPERTY(bool allExpanded READ allExpanded NOTIFY rowsChanged)
		/// The first and last highlighted row (indexes into rows), or -1 when
		/// nothing is highlighted.
		Q_PROPERTY(int highlightFirstRow READ highlightFirstRow NOTIFY rowsChanged)
		Q_PROPERTY(int highlightLastRow READ highlightLastRow NOTIFY rowsChanged)

	public:
		explicit CodeListingModel(QObject* parent = nullptr);

		QObject* navigator() const;
		void setNavigator(QObject* navigator);
		QObject* loader() const;
		void setLoader(QObject* loader);
		int elementIndex() const;
		void setElementIndex(int index);

		bool exists() const;
		QRectF bounds() const;
		QString fileName() const;
		QString language() const;
		bool showFileName() const;
		bool showLineNumbers() const;
		QString fontFamily() const;
		double maxFontSize() const;
		double minFontSize() const;
		QString status() const;
		QVariantList rows() const;
		int columns() const;
		int lineNumberDigits() const;
		bool hasHiddenSections() const;
		bool allExpanded() const;
		int highlightFirstRow() const;
		int highlightLastRow() const;

		/// Shows or hides hidden section `section` (a bar row's `section`).
		Q_INVOKABLE void toggleSection(int section);
		Q_INVOKABLE void setAllExpanded(bool expanded);
		/// These change the listing on the slide.
		Q_INVOKABLE void setShowLineNumbers(bool show);
		Q_INVOKABLE void setShowFileName(bool show);

	signals:
		void inputsChanged();
		void changed();
		void rowsChanged();
		/// The highlighted lines changed (after rowsChanged): e.g. a step moved
		/// the highlight, so a scrolled view can bring it into view.
		void highlightMoved();

	private:
		void reload();
		void collapseAll();
		void rebuildRows();
		void onLoaded(QUrl const& location);
		template <class Change>
		void editListing(Change change);

		QPointer<core::SlideNavigator> m_navigator;
		QPointer<CodeLoader> m_loader;
		int m_elementIndex = 0;

		bool m_exists = false;
		core::SourceCode m_listing;
		QString m_status;
		QString m_language;
		QString m_text;		 ///< the source text the lines below came from
		int m_tabWidth = -1; ///< ... with this tab width
		QStringList m_lines;
		QStringList m_html; ///< one per line
		std::vector<core::LineRange> m_sections;
		std::vector<bool> m_expanded; ///< one per section, opened by the presenter

		std::vector<core::LineRange> m_highlighted; ///< as of the last rebuildRows()
		QVariantList m_rows;
		int m_columns = 0;
		int m_highlightFirstRow = -1;
		int m_highlightLastRow = -1;
	};
} // namespace present::code
