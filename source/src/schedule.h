// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <cmath>

namespace iron {

// Rendering rate chosen in the Graphics menu. 30 is the stock game.
inline constexpr int minRate = 30;
inline constexpr int maxRate = 360;
inline constexpr int defaultRate = 60;
inline constexpr int presets[] = {30, 60, 120, 240, 360};

inline int clampRate(int rate) {
    return rate < minRate ? minRate : rate > maxRate ? maxRate : rate;
}

// Confirm cycles through the presets, upwards from the current value.
inline int nextPreset(int rate) {
    for (int preset : presets)
        if (preset > rate)
            return preset;
    return presets[0];
}

// Holding left or right repeats after 12 menu ticks (0.4 s), every other
// tick at first, then by 5 each tick after 2 seconds.
inline int heldStep(unsigned ticks) {
    if (ticks == 0)
        return 1;
    if (ticks < 12)
        return 0;
    if (ticks < 60)
        return (ticks - 12) % 2 == 0;
    return 5;
}

// Absolute timeline for one 30 Hz update and the frames displayed while
// it is current. Times are seconds on a monotonic clock.
//
// Update u owns the time range (start, end], end = start + 1/30. A frame
// presented at time t shows alpha = (t - start) * 30 between updates u-1
// and u, so the picture always matches its presentation time. Frames are
// spaced exactly 1/rate apart while the machine keeps up; when building a
// frame takes longer, the next one is presented as soon as it is ready
// instead of waiting for a later slot. Every update shows at least one
// frame, and a stall longer than one update restarts the timeline instead
// of racing the game to catch up.
class FrameClock {
public:
    static constexpr double period = 1.0 / 30.0;

    struct Frame {
        double time;
        float alpha;
    };

    void reset() { valid_ = false; }
    bool restarted() const { return restarted_; }
    double start() const { return start_; }
    double end() const { return end_; }

    void begin(double now, int rate) {
        restarted_ = !valid_ || rate != rate_ || now > end_ + period || now < end_ - 2 * period;
        if (restarted_) {
            start_ = now;
            end_ = now + period;
            rate_ = rate;
            interval_ = 1.0 / rate;
            last_ = now;
            valid_ = true;
        } else {
            start_ = end_;
            end_ += period;
        }
        shown_ = 0;
    }

    // ready is the earliest time the next frame can be presented: now plus
    // the expected cost of building it.
    bool next(double ready, Frame& frame) {
        constexpr double epsilon = 1.0e-6;
        double time = last_ + interval_;
        time = time > start_ + epsilon ? time : start_ + interval_;
        time = ready > time ? ready : time;
        if (time <= end_ + epsilon) {
            double alpha = (time - start_) / period;
            frame = {time, static_cast<float>(alpha > 1.0 ? 1.0 : alpha)};
        } else if (shown_ == 0) {
            frame = {time, 1.0f}; // late for this whole update: show it once now
        } else {
            return false;
        }
        last_ = time;
        ++shown_;
        return true;
    }

private:
    double start_ = 0;
    double end_ = 0;
    double interval_ = 1.0 / 60.0;
    double last_ = 0;
    int rate_ = 0;
    unsigned shown_ = 0;
    bool valid_ = false;
    bool restarted_ = false;
};

} // namespace iron
