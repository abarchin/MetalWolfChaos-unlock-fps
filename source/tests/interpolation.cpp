// SPDX-License-Identifier: GPL-3.0-only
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

} // namespace

int main() {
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
