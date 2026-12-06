#include "present/code/CodeListingModel.h"

#include "present/code/CodeHtml.h"
#include "present/code/CodeLoader.h"
#include "present/core/CodeLayout.h"
#include "present/core/Presentation.h"
#include "present/core/SlideNavigator.h"
#include "present/core/Steps.h"

#include <QVariantMap>

#include <algorithm>

namespace present::code
{
	CodeListingModel::CodeListingModel(QObject* parent)
		: QObject(parent)
	{
	}

	QObject* CodeListingModel::navigator() const
	{
		return m_navigator;
	}

	void CodeListingModel::setNavigator(QObject* navigator)
	{
		auto* typed = qobject_cast<core::SlideNavigator*>(navigator);
		if (typed == m_navigator)
		{
			return;
		}
		if (m_navigator)
		{
			disconnect(m_navigator, nullptr, this, nullptr);
		}
		m_navigator = typed;
		if (m_navigator)
		{
			connect(m_navigator, &core::SlideNavigator::currentChanged, this, &CodeListingModel::reload);
			connect(m_navigator, &core::SlideNavigator::stepChanged, this, &CodeListingModel::rebuildRows);
			// Any move, to another slide or step, folds opened sections away again.
			connect(m_navigator, &core::SlideNavigator::navigated, this, &CodeListingModel::collapseAll);
		}
		emit inputsChanged();
		reload();
	}

	QObject* CodeListingModel::loader() const
	{
		return m_loader;
	}

	void CodeListingModel::setLoader(QObject* loader)
	{
		auto* typed = qobject_cast<CodeLoader*>(loader);
		if (typed == m_loader)
		{
			return;
		}
		if (m_loader)
		{
			disconnect(m_loader, nullptr, this, nullptr);
		}
		m_loader = typed;
		if (m_loader)
		{
			connect(m_loader, &CodeLoader::changed, this, &CodeListingModel::onLoaded);
		}
		emit inputsChanged();
		reload();
	}

	int CodeListingModel::elementIndex() const
	{
		return m_elementIndex;
	}

	void CodeListingModel::setElementIndex(int index)
	{
		if (index != m_elementIndex)
		{
			m_elementIndex = index;
			emit inputsChanged();
			reload();
		}
	}

	bool CodeListingModel::exists() const
	{
		return m_exists;
	}

	QRectF CodeListingModel::bounds() const
	{
		return m_exists ? m_listing.bounds.toRectF() : QRectF();
	}

	QString CodeListingModel::fileName() const
	{
		return m_listing.displayName();
	}

	QString CodeListingModel::language() const
	{
		return m_language;
	}

	bool CodeListingModel::showFileName() const
	{
		return m_listing.showFileName;
	}

	bool CodeListingModel::showLineNumbers() const
	{
		return m_listing.showLineNumbers;
	}

	QString CodeListingModel::fontFamily() const
	{
		return m_listing.fontFamily;
	}

	double CodeListingModel::maxFontSize() const
	{
		return m_listing.maxFontSize;
	}

	double CodeListingModel::minFontSize() const
	{
		return m_listing.minFontSize;
	}

	QString CodeListingModel::status() const
	{
		return m_status;
	}

	QVariantList CodeListingModel::rows() const
	{
		return m_rows;
	}

	int CodeListingModel::columns() const
	{
		return m_columns;
	}

	int CodeListingModel::lineNumberDigits() const
	{
		return int(QString::number(std::max<qsizetype>(m_lines.size(), 1)).size());
	}

	bool CodeListingModel::hasHiddenSections() const
	{
		return !m_sections.empty();
	}

	bool CodeListingModel::allExpanded() const
	{
		return !m_expanded.empty() && std::all_of(m_expanded.begin(), m_expanded.end(), [](bool e) { return e; });
	}

	int CodeListingModel::highlightFirstRow() const
	{
		return m_highlightFirstRow;
	}

	int CodeListingModel::highlightLastRow() const
	{
		return m_highlightLastRow;
	}

	void CodeListingModel::toggleSection(int section)
	{
		if (section >= 0 && size_t(section) < m_expanded.size())
		{
			m_expanded[size_t(section)] = !m_expanded[size_t(section)];
			rebuildRows();
		}
	}

	void CodeListingModel::setAllExpanded(bool expanded)
	{
		std::fill(m_expanded.begin(), m_expanded.end(), expanded);
		rebuildRows();
	}

	void CodeListingModel::setShowLineNumbers(bool show)
	{
		editListing([show](core::SourceCode& listing) { listing.showLineNumbers = show; });
	}

	void CodeListingModel::setShowFileName(bool show)
	{
		editListing([show](core::SourceCode& listing) { listing.showFileName = show; });
	}

	template <class Change>
	void CodeListingModel::editListing(Change change)
	{
		if (!m_navigator || !m_navigator->hasCurrent() || !m_navigator->presentation())
		{
			return;
		}
		core::Slide slide = m_navigator->currentSlide();
		if (m_elementIndex < 0 || size_t(m_elementIndex) >= slide.code.size())
		{
			return;
		}
		change(slide.code[size_t(m_elementIndex)]);
		m_navigator->presentation()->setSlide(m_navigator->currentIndex(), slide); // -> reload()
	}

	void CodeListingModel::onLoaded(QUrl const& location)
	{
		if (m_exists && m_listing.text.isEmpty() && m_listing.location == location)
		{
			reload();
		}
	}

	void CodeListingModel::reload()
	{
		core::Slide const slide = m_navigator ? m_navigator->currentSlide() : core::Slide{};
		m_exists = m_elementIndex >= 0 && size_t(m_elementIndex) < slide.code.size();
		m_listing = m_exists ? slide.code[size_t(m_elementIndex)] : core::SourceCode{};

		// The text: inline, or from the loader.
		QString text;
		m_status.clear();
		if (!m_exists)
		{
		}
		else if (!m_listing.text.isEmpty())
		{
			text = m_listing.text;
		}
		else if (!m_loader)
		{
			m_status = tr("Loading…");
		}
		else
		{
			CodeLoader::Result const result = m_loader->get(m_listing.location);
			text = result.text;
			m_status = result.loading ? tr("Loading %1…").arg(m_listing.location.toDisplayString())
									  : result.error;
		}

		QString const language = core::canonicalLanguage(
			!m_listing.language.isEmpty() ? m_listing.language
										  : core::languageForFileName(m_listing.displayName()));
		if (text != m_text || language != m_language || m_listing.tabWidth != m_tabWidth)
		{
			m_text = text;
			m_language = language;
			m_tabWidth = m_listing.tabWidth;
			m_lines = text.isEmpty() ? QStringList() : splitLines(text, m_tabWidth);
			auto const tokens = core::highlight(m_lines, m_language);
			m_html.clear();
			for (qsizetype i = 0; i < m_lines.size(); ++i)
			{
				m_html.append(toHtml(m_lines[i], tokens[size_t(i)]));
			}
		}

		// Keep sections the presenter opened if they're still the same sections.
		std::vector<core::LineRange> const sections =
			core::normalized(m_listing.hidden, int(m_lines.size()));
		if (sections != m_sections)
		{
			m_sections = sections;
			m_expanded.assign(m_sections.size(), false);
		}
		emit changed();
		rebuildRows();
	}

	void CodeListingModel::collapseAll()
	{
		if (std::any_of(m_expanded.begin(), m_expanded.end(), [](bool e) { return e; }))
		{
			std::fill(m_expanded.begin(), m_expanded.end(), false);
			rebuildRows();
		}
	}

	void CodeListingModel::rebuildRows()
	{
		std::vector<core::LineRange> highlighted;
		if (m_exists && m_navigator)
		{
			if (auto const* highlight = core::stateAt(m_listing.highlights, m_navigator->step()))
			{
				highlighted = highlight->lines;
			}
		}

		m_rows.clear();
		m_columns = 0;
		m_highlightFirstRow = m_highlightLastRow = -1;
		for (core::CodeRow const& row :
			 core::layoutCode(int(m_lines.size()), m_sections, m_expanded, highlighted))
		{
			QVariantMap map;
			if (row.kind == core::CodeRow::Kind::Line)
			{
				map.insert(QStringLiteral("kind"), QStringLiteral("line"));
				map.insert(QStringLiteral("number"), row.line);
				map.insert(QStringLiteral("html"), m_html.value(row.line - 1));
				map.insert(QStringLiteral("highlighted"), row.highlighted);
				if (row.highlighted)
				{
					if (m_highlightFirstRow < 0)
					{
						m_highlightFirstRow = int(m_rows.size());
					}
					m_highlightLastRow = int(m_rows.size());
				}
				m_columns = std::max(m_columns, int(m_lines.value(row.line - 1).size()));
			}
			else
			{
				map.insert(QStringLiteral("kind"), QStringLiteral("bar"));
				map.insert(QStringLiteral("section"), row.section);
				map.insert(QStringLiteral("first"), row.range.first);
				map.insert(QStringLiteral("last"), row.range.last);
				map.insert(QStringLiteral("count"), row.range.last - row.range.first + 1);
				map.insert(QStringLiteral("expanded"), row.expanded);
			}
			m_rows.append(map);
		}
		emit rowsChanged();
		if (highlighted != m_highlighted)
		{
			m_highlighted = highlighted;
			emit highlightMoved();
		}
	}
} // namespace present::code
