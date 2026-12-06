#include "present/core/SpeakerNotes.h"

#include <QList>

namespace present::core
{
	int notesAnchor(QStringView line)
	{
		line = line.trimmed();
		qsizetype const close = line.indexOf(u']');
		if (!line.startsWith(u'[') || close < 2)
		{
			return -1;
		}
		bool ok = false;
		int const step = line.mid(1, close - 1).toInt(&ok);
		return ok && step >= 0 ? step : -1;
	}

	NotesSection notesForStep(QStringView notes, int step)
	{
		QList<QStringView> const lines = notes.split(u'\n');
		// The section's anchor so far: step 0 from the top, until an anchor says otherwise.
		int bestStep = 0;
		NotesSection best{0, -1};
		NotesSection current{0, -1};
		int currentStep = 0;
		auto const finish = [&](int lastLine)
		{
			current.lastLine = lastLine;
			if (currentStep <= step && currentStep >= bestStep)
			{
				bestStep = currentStep;
				best = current;
			}
		};
		for (int i = 0; i < int(lines.size()); ++i)
		{
			if (int const anchor = notesAnchor(lines[i]); anchor >= 0)
			{
				finish(i - 1);
				current = {i, -1};
				currentStep = anchor;
			}
		}
		finish(int(lines.size()) - 1);
		return best.lastLine < best.firstLine ? NotesSection{} : best;
	}
} // namespace present::core
