// SPDX-License-Identifier: GPL-3.0-only
#pragma once

namespace iron {

struct Timing {
    float fps;
    float step;
};

constexpr Timing stock{30.0f, 1.0f};

enum class Mode { stock30, interpolated, movie, external };

// A decision covers one complete game iteration, including all of its
// displayed frames. Never scale the simulation step. Several game systems
// advance by one on every iteration even if the shared floating-point
// clock is scaled.
class Controller {
public:
    explicit Controller(bool enabled = true) : enabled_(enabled) {}

    bool enabled() const { return enabled_; }

    Mode frame(Timing live, bool mission, bool movie, bool focused, bool keyDown, int rate) {
        if (focused && keyDown && !keyWasDown_)
            enabled_ = !enabled_;
        keyWasDown_ = keyDown;
        if (movie)
            return Mode::movie;
        if (live.fps != stock.fps || live.step != stock.step)
            return Mode::external;
        return enabled_ && mission && rate > 30 ? Mode::interpolated : Mode::stock30;
    }

private:
    bool enabled_;
    bool keyWasDown_ = false;
};

} // namespace iron
