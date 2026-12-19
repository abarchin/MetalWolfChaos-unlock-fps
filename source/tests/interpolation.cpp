// SPDX-License-Identifier: GPL-3.0-only
#include "hud.h"
#include "interpolation.h"

#include <cstdlib>
#include <initializer_list>
#include <cmath>
#include <cstdio>

using namespace iron;

#define check(condition)                                                     \
    do {                                                                     \
        if (!(condition)) {                                                  \
            std::printf("%s:%d: check failed: %s\n", __FILE__, __LINE__, #condition); \
            std::exit(1);                                                    \
        }                                                                    \
    } while (0)

namespace {

// Rotation about Y by angle, with per-axis scale and a translation.
World yaw(float angle, Vec3 scale, Vec3 position) {
    const float c = std::cos(angle), s = std::sin(angle);
    const Vec3 x{c * scale.x, 0, -s * scale.x};
    return {{0, scale.y, 0}, x.x, Vec3{s, 0, c} * scale.z, x.y, position, x.z};
}

bool near(float a, float b) { return std::abs(a - b) < 1.0e-3f; }

template<class Matrix>
bool midpoint(const Matrix& a, const Matrix& b, Matrix& out) {
    Pair pair{};
    if (!prepare(a, b, pair))
        return false;
    blend(pair, 0.5f, out);
    return true;
}

bool same(const World& a, const World& b) {
    const float* p = &a.y.x;
    const float* q = &b.y.x;
    for (int i = 0; i < 12; ++i)
        if (!near(p[i], q[i]))
            return false;
    return true;
}

// A camera as the game builds it: yaw about Y, then the view matrix.
GameCamera lookFrom(float angle, Vec3 position) {
    GameCamera c{};
    const auto axes = yaw(angle, {1, 1, 1}, position);
    setAxes(c, axes, axes);
    return c;
}

// Camera-space coordinates of a world point.
Vec3 seen(const GameCamera& c, Vec3 p) {
    const float* m = c.view.m;
    return {p.x*m[0] + p.y*m[4] + p.z*m[8] + m[12], p.x*m[1] + p.y*m[5] + p.z*m[9] + m[13],
            p.x*m[2] + p.y*m[6] + p.z*m[10] + m[14]};
}

bool same(Vec3 a, Vec3 b) { return near(a.x, b.x) && near(a.y, b.y) && near(a.z, b.z); }

void hud() {
    // A real view matrix from the game: the axes are its columns.
    GameCamera live{};
    live.eye = {10, 20, 30};
    live.view = {{0.8f, 0, 0.6f, 0, 0, 1, 0, 0, -0.6f, 0, 0.8f, 0, 10, -20, -30, 1}};
    const auto axes = viewAxes(live);
    check(same(axes.x(), {0.8f, 0, -0.6f}) && same(axes.y, {0, 1, 0}) && same(axes.z, {0.6f, 0, 0.8f}));
    GameCamera rebuilt{};
    setAxes(rebuilt, axes, axes);
    for (int i = 0; i < 16; ++i)
        check(near(rebuilt.view.m[i], live.view.m[i]));

    // Halfway through a turn the picture is the halfway view, and the game
    // gets its own camera back bit for bit.
    Eye eye;
    GameCamera camera = lookFrom(0.0f, {0, 0, 0});
    eye.sample(&camera, false);
    check(!eye.moving());
    camera = lookFrom(0.4f, {10, 0, 0});
    const GameCamera final = camera;
    eye.sample(&camera, true);
    check(eye.moving());
    eye.apply(0.5f);
    const auto halfway = lookFrom(0.2f, {5, 0, 0});
    check(same(seen(camera, {100, 7, 50}), seen(halfway, {100, 7, 50})));
    check(same(camera.forward, halfway.forward) && same(camera.eye, halfway.eye));
    eye.restore();
    check(std::memcmp(&camera, &final, sizeof(camera)) == 0);
    eye.apply(1.0f);
    check(std::memcmp(&camera, &final, sizeof(camera)) == 0);
    // A cut is shown as it is. So is a camera the game has touched since.
    camera = lookFrom(2.4f, {10, 0, 0});
    eye.sample(&camera, true);
    check(!eye.moving());
    camera = lookFrom(2.5f, {10, 0, 0});
    eye.sample(&camera, true);
    camera.eye.x = 11;
    const GameCamera touched = camera;
    eye.apply(0.5f);
    eye.restore();
    check(std::memcmp(&camera, &touched, sizeof(camera)) == 0);

    // Markers follow the closest earlier point of the same code, whatever
    // the order, and a new or teleported one is not blended.
    Markers markers;
    markers.begin(false);
    markers.record(1, {0, 0, 0});
    markers.record(1, {1000, 0, 0});
    markers.record(2, {12, 0, 0});
    check(same(markers.at(1, {0, 0, 0}, 0.5f), {0, 0, 0}));
    markers.begin(true);
    check(same(markers.at(1, {1010, 0, 0}, 0.5f), {1005, 0, 0}));
    check(same(markers.at(1, {10, 0, 0}, 0.25f), {2.5f, 0, 0}));
    check(same(markers.at(1, {10, 0, 0}, 1.0f), {10, 0, 0}));
    check(same(markers.at(1, {5000, 0, 0}, 0.5f), {5000, 0, 0}));
    check(same(markers.at(3, {10, 0, 0}, 0.5f), {10, 0, 0}));
    for (unsigned i = 0; i < Markers::capacity + 10; ++i)
        markers.record(1, {0, 0, 0});
    markers.begin(false);
    check(same(markers.at(1, {10, 0, 0}, 0.5f), {10, 0, 0}));

    // Any number of extra frames leaves the state of a single one behind.
    int timer = 7, random = 100;
    Rewind<8> state;
    check(state.add(&timer, 4) && state.add(&random, 4) && !state.add(&timer, 4));
    const auto draw = [&] { ++timer; random = random * 31 + 5; };
    state.save();
    draw();
    const int once = random;
    for (int i = 0; i < 11; ++i) {
        state.restore();
        draw();
    }
    check(timer == 8 && random == once);
}

} // namespace

int main() {
    hud();
    World out{};
    const Vec3 unit{1, 1, 1};

    check(midpoint(yaw(0, unit, {0, 0, 0}), yaw(0.4f, unit, {10, 0, 0}), out));
    check(same(out, yaw(0.2f, unit, {5, 0, 0})));

    // Soldier roots carry a uniform 1.2 scale that must survive.
    const Vec3 soldier{1.2f, 1.2f, 1.2f};
    check(midpoint(yaw(0, soldier, {0, 0, 0}), yaw(0.4f, soldier, {0, 0, 8}), out));
    check(same(out, yaw(0.2f, soldier, {0, 0, 4})));

    // The Lupus root is mirrored (determinant -1). Keep its handedness.
    const auto mirror = [](World m) { m.y = m.y * -1.0f; return m; };
    check(midpoint(mirror(yaw(0, unit, {})), mirror(yaw(0.4f, unit, {0, 0, 8})), out));
    check(same(out, mirror(yaw(0.2f, unit, {0, 0, 4}))));

    // Gradual uniform scaling is averaged. Particle quads are not touched.
    check(midpoint(yaw(0, {1, 1, 1}, {}), yaw(0, {1.1f, 1.1f, 1.1f}, {}), out));
    check(same(out, yaw(0, {1.05f, 1.05f, 1.05f}, {})));
    check(!midpoint(yaw(0, {3.8f, 3.8f, 1}, {}), yaw(0.1f, {3.8f, 3.8f, 1}, {}), out));

    // Hidden parts, popping scale, cuts and half turns are left alone.
    check(!midpoint(yaw(0, {0, 0, 0}, {}), yaw(0, unit, {}), out));
    check(!midpoint(yaw(0, unit, {}), yaw(0, {2, 2, 2}, {}), out));
    check(!midpoint(yaw(0, unit, {}), yaw(0, unit, {5000, 0, 0}), out));
    check(!midpoint(yaw(0, unit, {}), yaw(3.0f, unit, {}), out));

    // Palette rows are X, Y, Z, translation. Round-trip a mirrored bone.
    const auto palette = [](const World& w) {
        const auto x = w.x();
        return Mat4{{x.x, x.y, x.z, 0, w.y.x, w.y.y, w.y.z, 0, w.z.x, w.z.y, w.z.z, 0,
                     w.position.x, w.position.y, w.position.z, 1}};
    };
    Mat4 bone{};
    check(midpoint(palette(mirror(yaw(0, unit, {-47, -1853, 490}))),
                    palette(mirror(yaw(0.3f, unit, {-41, -1850, 496}))), bone));
    World back{};
    check(toWorld(bone, back) && same(back, mirror(yaw(0.15f, unit, {-44, -1851.5f, 493}))));
    Mat4 projective = palette(yaw(0, unit, {}));
    projective.m[15] = 0.5f;
    check(!midpoint(projective, palette(yaw(0.1f, unit, {})), bone));

    // Any fraction of the update, both ends exact, across the 0/2pi seam.
    Pair pair{};
    const auto from = mirror(yaw(-0.3f, soldier, {10, 20, 30}));
    const auto to = mirror(yaw(0.5f, soldier, {50, 20, -10}));
    check(prepare(from, to, pair));
    check(same(blend(pair, 0.0f), from) && same(blend(pair, 1.0f), to));
    for (float t : {0.125f, 0.25f, 1.0f / 3.0f, 0.75f, 0.9f})
        check(same(blend(pair, t), mirror(yaw(-0.3f + 0.8f * t, soldier, {10 + 40 * t, 20, 30 - 40 * t}))));
    check(prepare(yaw(3.0f, unit, {}), yaw(-3.0f, unit, {}), pair));
    check(same(blend(pair, 0.5f), yaw(3.14159265f, unit, {})));
    // Handedness may not change across an update.
    check(!prepare(yaw(0, unit, {}), mirror(yaw(0, unit, {})), pair));

    std::puts("Interpolation tests passed.");
}
