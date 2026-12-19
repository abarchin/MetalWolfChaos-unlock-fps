// SPDX-License-Identifier: GPL-3.0-only
#include "timing.h"
#include "schedule.h"

#include <cstdlib>
#include <initializer_list>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace iron;

#define check(condition)                                                     \
    do {                                                                     \
        if (!(condition)) {                                                  \
            std::printf("%s:%d: check failed: %s\n", __FILE__, __LINE__, #condition); \
            std::exit(1);                                                    \
        }                                                                    \
    } while (0)

namespace {

bool near(double a, double b) { return std::abs(a - b) < 1.0e-6; }

// Run one update window with no rendering cost, returning frame times
// and alphas. The clock "waits" by jumping to each frame's time.
std::vector<FrameClock::Frame> window(FrameClock& clock, double& now, int rate, double cost = 0) {
    clock.begin(now, rate);
    std::vector<FrameClock::Frame> frames;
    FrameClock::Frame frame{};
    while (clock.next(now + cost, frame)) {
        frames.push_back(frame);
        now = frame.time > now + cost ? frame.time : now + cost;
    }
    return frames;
}

void controller() {
    Controller automatic;
    const auto sample = [&](bool mission, bool down, bool focus = true, int rate = 60) {
        return automatic.frame(stock, mission, false, focus, down, rate);
    };
    check(sample(false, false) == Mode::stock30);
    check(sample(true, false) == Mode::interpolated);
    check(sample(true, false, true, 30) == Mode::stock30);
    check(sample(true, false, true, 360) == Mode::interpolated);
    check(sample(true, true) == Mode::stock30);
    check(sample(true, true) == Mode::stock30);
    check(sample(true, false, false) == Mode::stock30);
    check(sample(true, true, false) == Mode::stock30);
    check(sample(true, true) == Mode::stock30);
    check(sample(true, false) == Mode::stock30);
    check(sample(false, true) == Mode::stock30);
    check(sample(true, true) == Mode::interpolated);

    Controller manual(false);
    check(manual.frame(stock, true, false, true, false, 60) == Mode::stock30);
    check(manual.frame(stock, true, false, true, true, 60) == Mode::interpolated);
    check(manual.frame(stock, true, true, true, false, 60) == Mode::movie);
    check(manual.frame({29.97f, 1}, true, true, true, false, 60) == Mode::movie);
    check(manual.frame({60, 1}, true, false, true, false, 60) == Mode::external);
    check(manual.frame({0, 1}, true, false, true, false, 60) == Mode::external);
    check(manual.frame({30, .5f}, true, false, true, false, 60) == Mode::external);
    check(manual.frame({75, .5f}, true, false, true, false, 60) == Mode::external);
}

void rates() {
    check(clampRate(0) == 30 && clampRate(30) == 30 && clampRate(144) == 144 && clampRate(999) == 480);
    const int expected[] = {30, 60, 90, 120, 144, 165, 240, 360, 480};
    const int count = sizeof(expected) / sizeof(*expected);
    check(stepRate(30, -1) == 30 && stepRate(480, 1) == 480);
    for (int i = 0; i + 1 < count; ++i) {
        check(stepRate(expected[i], 1) == expected[i + 1]);
        check(stepRate(expected[i + 1], -1) == expected[i]);
    }
    // A custom rate from the ini moves to its neighbours.
    check(stepRate(75, 1) == 90 && stepRate(75, -1) == 60);
    check(stepRate(479, 1) == 480 && stepRate(31, -1) == 30);
}

void schedule() {
    // Integer multiples: evenly spaced frames ending on the update itself.
    for (int rate : {60, 90, 120, 240, 360, 480}) {
        FrameClock clock;
        double now = 100.0;
        window(clock, now, rate); // first window restarts the timeline
        check(clock.restarted());
        for (int u = 0; u < 30; ++u) {
            const double start = now;
            const auto frames = window(clock, now, rate);
            check(!clock.restarted());
            const int n = rate / 30;
            check(static_cast<int>(frames.size()) == n);
            for (int k = 0; k < n; ++k) {
                check(near(frames[k].time, start + (k + 1.0) / rate));
                check(std::abs(frames[k].alpha - (k + 1.0f) / n) < 1.0e-5f);
            }
            check(near(now, start + FrameClock::period));
        }
    }

    // Not a multiple of 30, such as 144 Hz with 4 or 5 frames per update:
    // one uniform grid, 30 updates/s.
    for (int rate : {144, 165}) {
        FrameClock clock;
        double now = 5.0;
        window(clock, now, rate);
        double last = now;
        unsigned total = 0;
        for (int u = 0; u < 30; ++u) {
            for (const auto& f : window(clock, now, rate)) {
                check(std::abs((f.time - last) * rate - 1.0) < 1.0e-6);
                check(f.alpha > 0.0f && f.alpha <= 1.0f);
                last = f.time;
                ++total;
            }
        }
        check(total == static_cast<unsigned>(rate));
    }

    // Too slow for 360: frames follow the build cost evenly instead of
    // waiting for later slots, and the game keeps 30 updates per second.
    {
        FrameClock clock;
        double now = 0.0;
        window(clock, now, 360, 0.004);
        double last = now;
        unsigned total = 0;
        for (int u = 0; u < 30; ++u) {
            const double start = clock.end();
            const auto frames = window(clock, now, 360, 0.004);
            check(!frames.empty() && frames.size() < 12);
            for (const auto& f : frames) {
                check(f.time - last > 1.0 / 360 - 1.0e-9 && f.time - last < 0.004 + 1.0e-9);
                check(std::abs(f.alpha - (f.time - start) * 30) < 1.0e-4);
                last = f.time;
                ++total;
            }
            check(frames.back().time <= start + FrameClock::period + 1.0e-6);
        }
        check(total > 30 * 7);
        check(now < 31 * FrameClock::period + 0.005); // the game keeps 30 updates per second
    }

    // A short hitch is absorbed; the update still shows one frame.
    {
        FrameClock clock;
        double now = 0.0;
        window(clock, now, 120);
        window(clock, now, 120);
        now += 0.032; // a stall inside the game update, then 2 ms to render
        const auto frames = window(clock, now, 120, 0.002);
        check(!clock.restarted() && frames.size() == 1 && frames[0].alpha == 1.0f);
        const auto after = window(clock, now, 120);
        check(!clock.restarted() && !after.empty());
        // A long stall restarts the timeline rather than rushing updates.
        now += 0.5;
        window(clock, now, 120);
        check(clock.restarted());
        // So does a new rate.
        window(clock, now, 240);
        check(clock.restarted());
    }
}

} // namespace

int main() {
    controller();
    rates();
    schedule();
    std::puts("Timing, hotkey, rate and schedule tests passed.");
}
