#pragma once

// Panic hide: one key press clears the screen and stops aim and trigger, and
// the next press brings the overlay back the way it was. Pure state so the
// tests can check both presses without a window or a game.

namespace wraith::panic {

struct State {
    bool active = false;
    bool overlayHiddenBefore = false;
};

// One key press flips panic. Turning it on remembers whether the overlay draw
// was already hidden by the overlay key; turning it off puts that back.
inline bool press(State& state, bool overlayHidden)
{
    if (state.active) {
        state.active = false;
    } else {
        state.active = true;
        state.overlayHiddenBefore = overlayHidden;
    }
    return state.active;
}

// True while the overlay must draw nothing and the window stays hidden.
inline bool hidesDraw(const State& state, bool overlayHidden)
{
    return state.active || overlayHidden;
}

// True while aim and trigger must do nothing.
inline bool blocksInput(const State& state)
{
    return state.active;
}

} // namespace wraith::panic
