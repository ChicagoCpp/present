#include "present/core/SlideTimes.h"

#include <algorithm>

namespace present::core
{
	QString youTubeTimestamp(qint64 ms)
	{
		qint64 const seconds = std::max<qint64>(0, ms) / 1000;
		qint64 const hours = seconds / 3600;
		qint64 const minutes = seconds / 60 % 60;
		QString const secondsPart = QStringLiteral("%1").arg(seconds % 60, 2, 10, QLatin1Char('0'));
		if (hours > 0)
		{
			return QStringLiteral("%1:%2:%3").arg(hours).arg(minutes, 2, 10, QLatin1Char('0')).arg(secondsPart);
		}
		return QStringLiteral("%1:%2").arg(minutes).arg(secondsPart);
	}

	QString csvField(QString const& text)
	{
		if (!text.contains(u',') && !text.contains(u'"') && !text.contains(u'\n') && !text.contains(u'\r'))
		{
			return text;
		}
		QString quoted = text;
		quoted.replace(u'"', QStringLiteral("\"\""));
		return u'"' + quoted + u'"';
	}

	QString SlideTimes::header()
	{
		return QStringLiteral("time,title\n");
	}

	std::optional<QString> SlideTimes::firstVisit(int index, qint64 ms, QString const& title)
	{
		if (index < 0 || m_shown.contains(index))
		{
			return std::nullopt;
		}
		m_shown.insert(index);
		QString const name = title.trimmed().isEmpty() ? QStringLiteral("Slide %1").arg(index + 1) : title;
		return youTubeTimestamp(ms) + u',' + csvField(name) + u'\n';
	}
} // namespace present::core
