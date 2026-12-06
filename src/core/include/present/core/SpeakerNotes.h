#pragma once

#include <QStringView>

// Speaker notes can follow a slide's steps (see Steps.h). A line that starts
// with a step number in brackets, "[2] Now the loop...", begins that step's
// part of the notes; the part runs until the next such line. Text before the
// first anchor belongs to the slide as first shown (step 0).

namespace present::core
{
	/// Lines of the notes (counted from 0), first to last inclusive.
	struct NotesSection
	{
		int firstLine = -1; ///< -1: no section
		int lastLine = -1;

		bool isEmpty() const
		{
			return firstLine < 0;
		}
		friend bool operator==(NotesSection const&, NotesSection const&) = default;
	};

	/// The step number a notes line anchors, or -1 if it doesn't start with
	/// one. Leading spaces are allowed: "  [3] text" anchors step 3.
	int notesAnchor(QStringView line);

	/// The part of `notes` for `step`: the one under the greatest anchor that
	/// is <= step, as with the other elements' states. Empty when that part has
	/// no lines (e.g. step 0 when the notes start with an anchor).
	NotesSection notesForStep(QStringView notes, int step);
} // namespace present::core
