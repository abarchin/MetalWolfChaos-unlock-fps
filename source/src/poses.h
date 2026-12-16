// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "interpolation.h"

namespace iron {

// Double-buffer only the matrices actually submitted to Phyre. A prior
// frame can provide values, never a pointer for writing into the new scene.
// With Hierarchy, matrix 0 is a root whose discontinuity (a cut or a
// teleport) also suppresses every other matrix of that object.
//
// visit() pairs each matrix with its previous value once per update.
// apply(t) writes a blend for one displayed frame and restore() puts the
// update's own values back. A matrix is only written while it still holds
// exactly the value sampled for this update, so a buffer that the game
// moved or reused between frames is never touched.
template<class Matrix, std::size_t Objects, std::size_t Matrices, bool Hierarchy>
class Poses {
    struct Batch {
        std::uintptr_t identity;
        std::uintptr_t address;
        unsigned offset;
        unsigned count;
    };
    struct Sample {
        Batch objects[Objects];
        Matrix matrices[Matrices];
        unsigned count;
        unsigned used;
    };
    struct Change {
        Matrix* target;
        unsigned offset;
        Pair pair;
    };
    Sample samples_[2]{};
    Change changes_[Matrices]{};
    bool written_[Matrices]{};
    unsigned index_ = 0;
    unsigned cursor_ = 0;
    unsigned changed_ = 0;
    unsigned writes_ = 0;
    bool dirty_ = false;

public:
    void begin(bool continuous) {
        restore();
        index_ ^= 1;
        auto& current = samples_[index_];
        current.used = current.count = cursor_ = changed_ = writes_ = 0;
        if (!continuous)
            samples_[index_ ^ 1].count = 0;
    }

    // Visit each object exactly once, in increasing identity order.
    void visit(std::uintptr_t identity, Matrix* target, unsigned count) {
        auto& current = samples_[index_];
        const auto& previous = samples_[index_ ^ 1];
        if (!target || !count || current.count >= Objects || count > Matrices - current.used ||
            (current.count && current.objects[current.count - 1].identity >= identity))
            return;
        const auto address = reinterpret_cast<std::uintptr_t>(target);
        current.objects[current.count++] = {identity, address, current.used, count};
        const unsigned offset = current.used;
        std::memcpy(&current.matrices[offset], target, sizeof(Matrix) * count);
        current.used += count;
        while (cursor_ < previous.count && previous.objects[cursor_].identity < identity)
            ++cursor_;
        if (cursor_ == previous.count)
            return;
        const auto& last = previous.objects[cursor_];
        if (last.identity != identity || last.address != address || last.count != count)
            return;
        for (unsigned i = 0; i < count; ++i) {
            const auto& a = previous.matrices[last.offset + i];
            const auto& b = current.matrices[offset + i];
            if (std::memcmp(&a, &b, sizeof(Matrix)) == 0)
                continue;
            auto& change = changes_[changed_];
            if (prepare(a, b, change.pair)) {
                change.target = target + i;
                change.offset = offset + i;
                ++changed_;
                continue;
            }
            // A discontinuity in the root also invalidates all children.
            if constexpr (Hierarchy) {
                if (i == 0)
                    break;
            }
        }
    }

    unsigned objects() const { return samples_[index_].count; }
    unsigned changed() const { return changed_; }
    unsigned writes() const { return writes_; }

    void apply(float t) {
        restore();
        const auto& current = samples_[index_];
        writes_ = 0;
        // Marked first, so that restore() stays correct even if a write faults.
        std::memset(written_, 0, sizeof(bool) * changed_);
        dirty_ = true;
        for (unsigned i = 0; i < changed_; ++i) {
            const auto& change = changes_[i];
            written_[i] = std::memcmp(change.target, &current.matrices[change.offset],
                                      sizeof(Matrix)) == 0;
            if (!written_[i])
                continue;
            Matrix value{};
            blend(change.pair, t, value);
            std::memcpy(change.target, &value, sizeof(Matrix));
            ++writes_;
        }
    }

    void restore() {
        if (!dirty_)
            return;
        const auto& current = samples_[index_];
        for (unsigned i = changed_; i-- > 0;) {
            if (written_[i])
                std::memcpy(changes_[i].target, &current.matrices[changes_[i].offset],
                            sizeof(Matrix));
        }
        dirty_ = false;
    }
};

} // namespace iron
