#include "present/core/PdfView.h"

#include "present/core/Steps.h"
#include "present/core/WebPage.h"

#include <QDebug>
#include <QFileInfo>
#include <QRegularExpression>

namespace present::core
{
	namespace
	{
		/// A fraction from the short form: "0.5", ".5" or "1".
		bool fraction(QStringView text, double& value)
		{
			bool ok = false;
			value = text.toDouble(&ok);
			return ok && value >= 0.0 && value <= 1.0;
		}

		/// `where` in the short form (see PdfView.h) into `page`; false if
		/// it doesn't parse.
		bool parseWhere(QStringView where, PdfPage& page)
		{
			if (where.isEmpty() || where.compare(u"page", Qt::CaseInsensitive) == 0)
			{
				return true;
			}
			if (where.compare(u"top", Qt::CaseInsensitive) == 0)
			{
				page.fitWidth = true;
				page.region.y = 0.0;
				return true;
			}
			if (where.compare(u"bottom", Qt::CaseInsensitive) == 0)
			{
				page.fitWidth = true;
				page.region.y = 1.0; // clamped to the last screenful when shown
				return true;
			}
			if (where.startsWith(u'@'))
			{
				page.fitWidth = true;
				return fraction(where.mid(1).trimmed(), page.region.y);
			}
			QList<QStringView> const numbers = where.split(u',');
			if (numbers.size() != 4)
			{
				return false;
			}
			PageRect& region = page.region;
			return fraction(numbers[0].trimmed(), region.x) && fraction(numbers[1].trimmed(), region.y)
				   && fraction(numbers[2].trimmed(), region.width)
				   && fraction(numbers[3].trimmed(), region.height) && region.width > 0.0
				   && region.height > 0.0;
		}
	} // namespace

	std::vector<PdfPage> pdfPages(QStringView spec)
	{
		std::vector<PdfPage> result;
		int previousStep = -1; // so the first unnumbered part is step 0
		for (QStringView part : spec.split(u'|'))
		{
			part = part.trimmed();
			if (part.isEmpty())
			{
				continue;
			}
			PdfPage page{.step = previousStep + 1};
			if (qsizetype const colon = part.indexOf(u':'); colon >= 0)
			{
				bool ok = false;
				page.step = part.left(colon).trimmed().toInt(&ok);
				if (!ok || page.step < 0)
				{
					qWarning() << "present: ignoring PDF part" << part.toString() << "in" << spec.toString();
					continue;
				}
				part = part.mid(colon + 1).trimmed();
			}
			qsizetype const space = part.indexOf(u' ');
			bool ok = false;
			page.page = part.left(space).toInt(&ok);
			QStringView const where = space < 0 ? QStringView() : part.mid(space + 1).trimmed();
			if (!ok || page.page < 1 || !parseWhere(where, page))
			{
				qWarning() << "present: ignoring PDF part" << part.toString() << "in" << spec.toString();
				continue;
			}
			result.push_back(page);
			previousStep = page.step;
		}
		return result;
	}

	PdfPage pdfPageAt(PdfView const& view, int step)
	{
		PdfPage const* page = stateAt(view.pages, step);
		return page ? *page : PdfPage{};
	}

	QString paperNumber(QUrl const& source)
	{
		static QRegularExpression const paper(
			QStringLiteral("^([pn])(\\d{4})(r(\\d+))?\\.pdf$"), QRegularExpression::CaseInsensitiveOption);
		QRegularExpressionMatch const match = paper.match(QFileInfo(source.path()).fileName());
		return match.hasMatch() ? match.captured(1).toUpper() + match.captured(2)
									  + (match.hasCaptured(3) ? u'R' + match.captured(4) : QString())
								: QString();
	}

	QVariantMap toVariant(PdfView const& view, int step)
	{
		PdfPage const page = pdfPageAt(view, step);
		return {
			{QStringLiteral("source"), view.source.toString()},
			{QStringLiteral("bounds"), view.bounds.toRectF()},
			{QStringLiteral("page"), page.page},
			{QStringLiteral("region"), page.region.toRectF()},
			{QStringLiteral("fitWidth"), page.fitWidth},
			{QStringLiteral("transition"), toVariant(view.change)},
			{QStringLiteral("showCaption"), view.showCaption},
			{QStringLiteral("caption"), view.caption},
			{QStringLiteral("paper"), paperNumber(view.source)},
			{QStringLiteral("fileName"), QFileInfo(view.source.path()).fileName()},
			{QStringLiteral("address"),
			 view.source.isLocalFile() ? view.source.toLocalFile() : shortAddress(view.source)},
		};
	}
} // namespace present::core
