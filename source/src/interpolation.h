// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace iron {

struct Vec3 {
    float x, y, z;
};

inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x+b.x, a.y+b.y, a.z+b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x-b.x, a.y-b.y, a.z-b.z}; }
inline Vec3 operator*(Vec3 a, float b) { return {a.x*b, a.y*b, a.z*b}; }
inline float dot(Vec3 a, Vec3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x};
}
inline Vec3 lerp(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }

// Phyre stores each component of the X basis in the fourth lane of
// the other vectors. This layout is shared by the camera and PWorldMatrix.
struct World {
    Vec3 y;
    float xx;
    Vec3 z;
    float xy;
    Vec3 position;
    float xz;

    Vec3 x() const { return {xx, xy, xz}; }
};
static_assert(sizeof(World) == 48);

inline World makeWorld(Vec3 x, Vec3 y, Vec3 z, Vec3 position) {
    return {y, x.x, z, x.y, position, x.z};
}

inline bool finite(Vec3 v) {
    return std::abs(v.x) < 1.0e8f && std::abs(v.y) < 1.0e8f && std::abs(v.z) < 1.0e8f;
}

inline bool nearUnit(Vec3 v) {
    return std::abs(dot(v, v) - 1.0f) < 0.003f;
}

inline bool rigid(const World& m) {
    return finite(m.position) && nearUnit(m.x()) && nearUnit(m.y) && nearUnit(m.z) &&
           std::abs(dot(m.x(), m.y)) < 0.003f && std::abs(dot(m.x(), m.z)) < 0.003f &&
           std::abs(dot(m.y, m.z)) < 0.003f;
}

inline float length(Vec3 v) { return std::sqrt(dot(v, v)); }

// Split a matrix into an orthonormal basis and a uniform scale. Character
// roots carry one (1.2 on soldiers), hidden parts a zero one. Particle
// quads use non-uniform scale and recycled slots, so they are rejected.
inline bool unscale(const World& m, World& unit, Vec3& scale) {
    scale = {length(m.x()), length(m.y), length(m.z)};
    if (!finite(m.position) || !(scale.x > 1.0e-3f && scale.y > 1.0e-3f && scale.z > 1.0e-3f) ||
        !finite(scale) || std::abs(scale.x - scale.y) > 0.02f * scale.x ||
        std::abs(scale.x - scale.z) > 0.02f * scale.x)
        return false;
    unit = makeWorld(m.x() * (1.0f / scale.x), m.y * (1.0f / scale.y), m.z * (1.0f / scale.z),
                     m.position);
    return rigid(unit);
}

inline bool similar(float a, float b) {
    return std::abs(a - b) <= 0.25f * (a > b ? a : b);
}

struct Quat {
    float x, y, z, w;
};

inline float dot(Quat a, Quat b) { return a.x*b.x + a.y*b.y + a.z*b.z + a.w*b.w; }

// Rows r0, r1, r2 of a proper rotation (determinant +1).
inline Quat toQuat(Vec3 r0, Vec3 r1, Vec3 r2) {
    Quat q{};
    const float trace = r0.x + r1.y + r2.z;
    if (trace > 0.0f) {
        const float s = std::sqrt(trace + 1.0f) * 2.0f;
        q = {(r2.y - r1.z) / s, (r0.z - r2.x) / s, (r1.x - r0.y) / s, 0.25f * s};
    } else if (r0.x > r1.y && r0.x > r2.z) {
        const float s = std::sqrt(1.0f + r0.x - r1.y - r2.z) * 2.0f;
        q = {0.25f * s, (r0.y + r1.x) / s, (r0.z + r2.x) / s, (r2.y - r1.z) / s};
    } else if (r1.y > r2.z) {
        const float s = std::sqrt(1.0f + r1.y - r0.x - r2.z) * 2.0f;
        q = {(r0.y + r1.x) / s, 0.25f * s, (r1.z + r2.y) / s, (r0.z - r2.x) / s};
    } else {
        const float s = std::sqrt(1.0f + r2.z - r0.x - r1.y) * 2.0f;
        q = {(r0.z + r2.x) / s, (r1.z + r2.y) / s, 0.25f * s, (r1.x - r0.y) / s};
    }
    const float n = 1.0f / std::sqrt(dot(q, q));
    return {q.x * n, q.y * n, q.z * n, q.w * n};
}

inline void fromQuat(Quat q, Vec3& r0, Vec3& r1, Vec3& r2) {
    const float xx = q.x*q.x, yy = q.y*q.y, zz = q.z*q.z;
    const float xy = q.x*q.y, xz = q.x*q.z, yz = q.y*q.z;
    const float wx = q.w*q.x, wy = q.w*q.y, wz = q.w*q.z;
    r0 = {1 - 2*(yy + zz), 2*(xy - wz), 2*(xz + wy)};
    r1 = {2*(xy + wz), 1 - 2*(xx + zz), 2*(yz - wx)};
    r2 = {2*(xz - wy), 2*(yz + wx), 1 - 2*(xx + yy)};
}

// A rigid transform with per-axis (nearly uniform) scale. A mirrored
// matrix (the Lupus root) has its X axis negated around the rotation.
struct Pose {
    Quat rotation;
    Vec3 position;
    Vec3 scale;
    bool mirrored;
};

inline bool decompose(const World& m, Pose& out) {
    World unit{};
    if (!unscale(m, unit, out.scale))
        return false;
    auto x = unit.x();
    out.mirrored = dot(x, cross(unit.y, unit.z)) < 0.0f;
    if (out.mirrored)
        x = x * -1.0f;
    out.rotation = toQuat(x, unit.y, unit.z);
    out.position = m.position;
    return true;
}

inline World compose(const Pose& p) {
    Vec3 x{}, y{}, z{};
    fromQuat(p.rotation, x, y, z);
    if (p.mirrored)
        x = x * -1.0f;
    return makeWorld(x * p.scale.x, y * p.scale.y, z * p.scale.z, p.position);
}

// Both ends of one matrix across an update, prepared once and blended
// for every displayed frame.
struct Pair {
    Pose from, to;
    float angle;      // between the rotations, in quaternion space
    float inverseSin; // 1 / sin(angle), 0 for a negligible angle
};

// Reject cuts, turns of 60 degrees or more within an update, sheared or
// hidden matrices, flips of handedness and sudden changes of scale.
inline bool prepare(const World& a, const World& b, Pair& out) {
    if (!decompose(a, out.from) || !decompose(b, out.to) || out.from.mirrored != out.to.mirrored ||
        !similar(out.from.scale.x, out.to.scale.x) || !similar(out.from.scale.y, out.to.scale.y) ||
        !similar(out.from.scale.z, out.to.scale.z))
        return false;
    const auto offset = out.to.position - out.from.position;
    if (dot(offset, offset) > 4000.0f * 4000.0f)
        return false;
    // |q1.q2| = cos(angle / 2). Take the shortest arc.
    float c = dot(out.from.rotation, out.to.rotation);
    if (c < 0.0f) {
        auto& q = out.to.rotation;
        q = {-q.x, -q.y, -q.z, -q.w};
        c = -c;
    }
    if (!(c > 0.8660254f))
        return false;
    out.angle = std::acos(c < 1.0f ? c : 1.0f);
    out.inverseSin = out.angle > 1.0e-4f ? 1.0f / std::sin(out.angle) : 0.0f;
    return true;
}

// Spherical blend of the rotation (constant angular speed across the
// update), linear blend of position and scale.
inline World blend(const Pair& p, float t) {
    const auto& a = p.from.rotation;
    const auto& b = p.to.rotation;
    float wa = 1.0f - t, wb = t;
    if (p.inverseSin != 0.0f) {
        wa = std::sin(wa * p.angle) * p.inverseSin;
        wb = std::sin(wb * p.angle) * p.inverseSin;
    }
    Quat q{a.x * wa + b.x * wb, a.y * wa + b.y * wb, a.z * wa + b.z * wb, a.w * wa + b.w * wb};
    const float n = 1.0f / std::sqrt(dot(q, q));
    q = {q.x * n, q.y * n, q.z * n, q.w * n};
    return compose({q, lerp(p.from.position, p.to.position, t), lerp(p.from.scale, p.to.scale, t),
                    p.from.mirrored});
}

// Skinning palette entry: row-major 4x4 with basis rows X, Y, Z and the
// translation in row 3. The fourth column must be (0, 0, 0, 1).
struct Mat4 {
    float m[16];
};
static_assert(sizeof(Mat4) == 64);

inline bool toWorld(const Mat4& a, World& out) {
    const float* r = a.m;
    if (r[3] != 0.0f || r[7] != 0.0f || r[11] != 0.0f || r[15] != 1.0f)
        return false;
    out = makeWorld({r[0], r[1], r[2]}, {r[4], r[5], r[6]}, {r[8], r[9], r[10]},
                    {r[12], r[13], r[14]});
    return true;
}

inline Mat4 toMat4(const World& w) {
    const auto x = w.x();
    return {{x.x, x.y, x.z, 0, w.y.x, w.y.y, w.y.z, 0, w.z.x, w.z.y, w.z.z, 0,
             w.position.x, w.position.y, w.position.z, 1}};
}

inline bool prepare(const Mat4& a, const Mat4& b, Pair& out) {
    World wa{}, wb{};
    return toWorld(a, wa) && toWorld(b, wb) && prepare(wa, wb, out);
}

inline void blend(const Pair& p, float t, World& out) { out = blend(p, t); }
inline void blend(const Pair& p, float t, Mat4& out) { out = toMat4(blend(p, t)); }

} // namespace iron
