// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "interpolation.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace iron {

// The game's own camera, kept next to the renderer's. Culling and every HUD
// marker are projected through it while the mission is drawn, so it has to
// show the same moment as the renderer's camera or markers slide over the
// picture whenever the view turns.
struct GameCamera {
    float mode;
    Vec3 eye;
    float unused[12];
    Vec3 right, up, forward; // without roll
    Mat4 view;               // row vectors, with roll
};
static_assert(offsetof(GameCamera, right) == 0x40 && offsetof(GameCamera, view) == 0x64 &&
              sizeof(GameCamera) == 0xa4);

// The columns of a view matrix are the camera's axes.
inline World viewAxes(const GameCamera& c) {
    const float* m = c.view.m;
    return makeWorld({m[0], m[4], m[8]}, {m[1], m[5], m[9]}, {m[2], m[6], m[10]}, c.eye);
}

inline void setAxes(GameCamera& c, const World& basis, const World& view) {
    c.eye = view.position;
    c.right = basis.x();
    c.up = basis.y;
    c.forward = basis.z;
    const auto x = view.x();
    c.view = {{x.x, view.y.x, view.z.x, 0, x.y, view.y.y, view.z.y, 0, x.z, view.y.z, view.z.z, 0,
               -dot(x, c.eye), -dot(view.y, c.eye), -dot(view.z, c.eye), 1}};
}

class Eye {
    GameCamera current_{};
    Pair basis_{}, view_{};
    GameCamera* target_ = nullptr;
    bool sampled_ = false, moving_ = false, written_ = false;

public:
    void sample(GameCamera* camera, bool continuous) {
        restore();
        const GameCamera last = current_;
        std::memcpy(&current_, camera, sizeof(current_));
        const auto basis = [](const GameCamera& c) {
            return makeWorld(c.right, c.up, c.forward, c.eye);
        };
        moving_ = continuous && sampled_ && target_ == camera &&
                  std::memcmp(&last, &current_, sizeof(last)) != 0 &&
                  prepare(basis(last), basis(current_), basis_) &&
                  prepare(viewAxes(last), viewAxes(current_), view_);
        target_ = camera;
        sampled_ = true;
    }

    bool moving() const { return moving_; }

    void apply(float t) {
        restore();
        if (!moving_ || t >= 1.0f || std::memcmp(target_, &current_, sizeof(current_)) != 0)
            return;
        GameCamera shown = current_;
        setAxes(shown, blend(basis_, t), blend(view_, t));
        written_ = true;
        std::memcpy(target_, &shown, sizeof(shown));
    }

    void restore() {
        if (written_)
            std::memcpy(target_, &current_, sizeof(current_));
        written_ = false;
    }
};

// World positions that the HUD projects to the screen: lock-on reticles and
// target labels. They belong to models that are drawn between two updates,
// so each is moved back along its path by the same amount. Points carry no
// identity. One is paired with the closest point that the same piece of HUD
// code projected in the previous update.
class Markers {
public:
    static constexpr unsigned capacity = 128;
    static constexpr float reach = 600.0f; // farthest plausible move per update

    void begin(bool continuous) {
        index_ ^= 1;
        lists_[index_].count = 0;
        if (!continuous)
            lists_[index_ ^ 1].count = 0;
    }

    // Once per update, for each point of the first displayed frame.
    void record(std::uintptr_t site, Vec3 point) {
        auto& list = lists_[index_];
        if (list.count < capacity)
            list.points[list.count++] = {site, point};
    }

    Vec3 at(std::uintptr_t site, Vec3 point, float t) const {
        const auto& last = lists_[index_ ^ 1];
        float best = reach * reach;
        const Vec3* from = nullptr;
        for (unsigned i = 0; i < last.count; ++i) {
            if (last.points[i].site != site)
                continue;
            const auto offset = last.points[i].position - point;
            const float distance = dot(offset, offset);
            if (distance < best) {
                best = distance;
                from = &last.points[i].position;
            }
        }
        return from && t < 1.0f ? lerp(*from, point, t) : point;
    }

private:
    struct Point {
        std::uintptr_t site;
        Vec3 position;
    };
    struct List {
        Point points[capacity];
        unsigned count;
    };
    List lists_[2]{};
    unsigned index_ = 0;
};

// Memory that the game's draw code advances by one step per call. An extra
// frame starts again from the state the first one saw, so that any number
// of frames leaves the same state behind as a single stock one.
template<std::size_t Capacity>
class Rewind {
    struct Block {
        void* address;
        unsigned offset, size;
    };
    static constexpr unsigned maxBlocks = 32;
    Block blocks_[maxBlocks]{};
    std::uint8_t bytes_[Capacity]{};
    unsigned count_ = 0, used_ = 0;

public:
    bool add(void* address, unsigned size) {
        if (count_ == maxBlocks || size > Capacity - used_)
            return false;
        blocks_[count_++] = {address, used_, size};
        used_ += size;
        return true;
    }

    void save() {
        for (unsigned i = 0; i < count_; ++i)
            std::memcpy(bytes_ + blocks_[i].offset, blocks_[i].address, blocks_[i].size);
    }

    void restore() const {
        for (unsigned i = 0; i < count_; ++i)
            std::memcpy(blocks_[i].address, bytes_ + blocks_[i].offset, blocks_[i].size);
    }
};

} // namespace iron
