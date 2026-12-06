#include "present/core/ImpactList.h"

#include <QDebug>
#include <QRandomGenerator>
#include <QRegularExpression>

#include <algorithm>
#include <cmath>
#include <numeric>

namespace present::core
{
	namespace
	{
		/// Splits on "|" but not "\|", and turns "\|" into "|".
		QStringList fieldTexts(QStringView line)
		{
			QStringList parts{QString()};
			for (qsizetype i = 0; i < line.size(); ++i)
			{
				if (line[i] == u'\\' && i + 1 < line.size() && line[i + 1] == u'|')
				{
					parts.back() += u'|';
					++i;
				}
				else if (line[i] == u'|')
				{
					parts.append(QString());
				}
				else
				{
					parts.back() += line[i];
				}
			}
			return parts;
		}

		/// "@0.3,0.4", "r-6", "x1.5": sets that on `item`; false if `word` isn't one.
		bool readPlacement(QStringView word, ImpactItem& item)
		{
			bool ok = false;
			if (word.startsWith(u'@'))
			{
				QList<QStringView> const xy = word.mid(1).split(u',');
				if (xy.size() == 2)
				{
					bool okX = false;
					bool okY = false;
					double const x = xy[0].toDouble(&okX);
					double const y = xy[1].toDouble(&okY);
					if (okX && okY)
					{
						item.position = QPointF(x, y);
						return true;
					}
				}
				return false;
			}
			if (word.startsWith(u'r'))
			{
				double const degrees = word.mid(1).toDouble(&ok);
				if (ok)
				{
					item.rotation = degrees;
				}
				return ok;
			}
			if (word.startsWith(u'x'))
			{
				double const scale = word.mid(1).toDouble(&ok);
				if (ok && scale > 0)
				{
					item.scale = scale;
					return true;
				}
				return false;
			}
			return false;
		}
	} // namespace

	std::vector<Placement> scatter(
		int count, PageRect const& area, double maxRotation, quint32 seed, double itemAspect)
	{
		std::vector<Placement> result;
		if (count <= 0)
		{
			return result;
		}
		// A grid of about `count` cells, each about the items' shape (in page
		// pixels: the page is 16:9). columns / rows = area aspect / item aspect.
		double const aspect = area.height > 0 ? (area.width * 16.0) / (area.height * 9.0) : 1.0;
		double const cellsWide = aspect / (itemAspect > 0 ? itemAspect : 1.0);
		int const columns = std::clamp(int(std::lround(std::sqrt(count * cellsWide))), 1, count);
		int const rows = (count + columns - 1) / columns;

		QRandomGenerator random(seed);
		std::vector<int> cells(size_t(columns * rows));
		std::iota(cells.begin(), cells.end(), 0);
		// Fisher-Yates, so the next item lands somewhere else, not next door.
		for (size_t i = cells.size() - 1; i > 0; --i)
		{
			std::swap(cells[i], cells[size_t(random.bounded(quint32(i + 1)))]);
		}

		double const cellWidth = area.width / columns;
		double const cellHeight = area.height / rows;
		result.reserve(size_t(count));
		for (int i = 0; i < count; ++i)
		{
			int const cell = cells[size_t(i)];
			// Anywhere in the middle 60% of its cell.
			double const jitterX = (random.generateDouble() - 0.5) * 0.6;
			double const jitterY = (random.generateDouble() - 0.5) * 0.6;
			double const turn = (random.generateDouble() * 2.0 - 1.0) * maxRotation;
			result.push_back(Placement{
				.position = QPointF(area.x + (cell % columns + 0.5 + jitterX) * cellWidth,
								   area.y + (cell / columns + 0.5 + jitterY) * cellHeight),
				.rotation = turn,
			});
		}
		return result;
	}

	std::vector<Placement> placements(ImpactList const& list, double itemAspect)
	{
		std::vector<Placement> result =
			scatter(int(list.items.size()), list.area, list.maxRotation, list.seed, itemAspect);
		for (size_t i = 0; i < result.size(); ++i)
		{
			ImpactItem const& item = list.items[i];
			result[i].position = item.position.value_or(result[i].position);
			result[i].rotation = item.rotation.value_or(result[i].rotation);
		}
		return result;
	}

	std::vector<ImpactItem> impacts(QStringView text, int firstStep)
	{
		static QRegularExpression const fieldName(QStringLiteral(R"(^\s*([A-Za-z0-9_-]+):\s)"));
		std::vector<ImpactItem> result;
		int nextStep = firstStep;
		for (QStringView line : text.split(u'\n'))
		{
			if (line.endsWith(u'\r'))
			{
				line.chop(1);
			}
			line = line.trimmed();
			if (line.isEmpty())
			{
				continue;
			}

			ImpactItem item;
			int step = nextStep;
			// "[step kind @x,y rN xN]"
			if (line.startsWith(u'['))
			{
				if (qsizetype const close = line.indexOf(u']'); close > 0)
				{
					for (QStringView word : line.mid(1, close - 1).split(u' ', Qt::SkipEmptyParts))
					{
						bool isNumber = false;
						int const number = word.toInt(&isNumber);
						if (isNumber && number >= 0)
						{
							step = number;
						}
						else if (auto const kind = transitionKind(word))
						{
							item.kind = *kind;
						}
						else if (!readPlacement(word, item))
						{
							qWarning() << "present: ignoring" << word.toString() << "in impact item" << line.toString();
						}
					}
					line = line.mid(close + 1).trimmed();
				}
			}

			// " (a colon and a space) ends a field's name; "text" by default.
			for (QString const& part : fieldTexts(line))
			{
				QString const trimmed = part.trimmed();
				if (trimmed.isEmpty())
				{
					continue;
				}
				// Matched with a space after the colon, so "name: value" but
				// not "12:30" or a URL's "https:".
				QRegularExpressionMatch const match = fieldName.match(trimmed + u' ');
				if (match.hasMatch())
				{
					QString const name = match.captured(1);
					item.fields[name] = (trimmed + u' ').mid(match.capturedEnd()).trimmed();
				}
				else
				{
					item.fields[QStringLiteral("text")] = trimmed;
				}
			}

			item.step = step;
			result.push_back(item);
			nextStep = step + 1;
		}
		return result;
	}
} // namespace present::core
