#pragma once

#include <vector>

// Steps: changes within one slide (a highlight moving through code, ...) that
// "next" walks through before it moves to the next slide, so one slide can do
// what other tools need a copy of the slide for at each change.
//
// Each element lists its states, each tagged with a step number the author
// picks. A slide's steps are all the numbers its elements use, in increasing
// order, so elements interleave: if a header file's listing changes at steps 1
// and 3 and the source file's at step 2, "next" goes 1, 2, 3. Step 0 is the
// slide as first shown.
//
// An element shows its latest state at or before the current step, and keeps
// it through other elements' steps (see stateAt()).

namespace present::core
{
	/// The state from `states` that applies at `step`: the one with the
	/// greatest `step` member that is <= `step` (the last such if several tie),
	/// or nullptr if every state comes later. `State` needs an `int step` member.
	template <class State>
	State const* stateAt(std::vector<State> const& states, int step)
	{
		State const* best = nullptr;
		for (State const& state : states)
		{
			if (state.step <= step && (!best || state.step >= best->step))
			{
				best = &state;
			}
		}
		return best;
	}
} // namespace present::core
