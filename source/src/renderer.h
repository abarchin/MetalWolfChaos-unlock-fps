// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "build_4390642.h"
#include "poses.h"

namespace iron {

// This read-only description of the x86 build deliberately covers only
// the fields needed to identify the renderer's current frame data.
class Renderer {
    using Address = std::uintptr_t;
    static constexpr unsigned stride = 0x1e18;
    static constexpr unsigned maxModels = 10000;
    static constexpr unsigned entrySize = 0x38;
    static constexpr unsigned meshInstanceSize = 0xe4;
    static constexpr unsigned meshInstanceFrame = 0x44;
    static constexpr unsigned maxLists = 32;
    static constexpr unsigned maxMeshInstances = 16;
    static constexpr unsigned maxSkinned = 2048;
    Address base_ = 0;
    Poses<World, 2, 2, true> cameras_;
    Poses<World, 2048, 8192, true> models_;
    Poses<Mat4, maxSkinned, 16384, false> palettes_;
    std::uint32_t* skinFrames_[maxSkinned]{};
    unsigned skinFrameCount_ = 0;

    static Address at(Address ptr, unsigned offset = 0) {
        Address result;
        std::memcpy(&result, reinterpret_cast<const void*>(ptr + offset), sizeof(result));
        return result;
    }

    void visitModels(Address base) {
        const auto first = at(base + xd::modelPool);
        const auto end = at(base + xd::modelPool, 4);
        const auto capacity = at(base + xd::modelPool, 8);
        if (!first || end < first || capacity < end || capacity - first > maxModels * stride ||
            (end - first) % stride || at(base + xd::scenePtr) != base + xd::scene)
            return;

        // Only active, unbatched game models whose first two linked
        // instance lists are PNode then PWorldMatrix. Each list entry is
        // {next, prev, ?, ?, owner, type, data, data, ?, flags, count, ?, count}.
        for (auto model = first; model < end; model += stride) {
            if (at(model, 0x44) != base + xd::scene || at(model, 0x30) != base + xd::instanceListName ||
                at(model, 0x34) == 0 || at(model, 0x38) != entrySize || at(model, 0x8b4) != 0)
                continue;
            const auto entries = at(model, 0x20);
            if (!entries || at(entries, 0x10) != model + 4 || at(entries, 0x14) != base + xd::nodeType)
                continue;
            const auto worlds = at(entries);
            if (!worlds || at(worlds, 4) != entries || at(worlds, 0x10) != model + 4 ||
                at(worlds, 0x14) != base + xd::worldType)
                continue;
            const auto data = at(worlds, 0x18);
            const auto count = at(worlds, 0x28);
            if (!data || !count || count > 256 || count != at(worlds, 0x30) ||
                count != at(entries, 0x28) || data != at(worlds, 0x1c))
                continue;
            models_.visit(model, reinterpret_cast<World*>(data), count);
            visitPalette(model, worlds, data, count);
        }
    }

    // Skinned meshes are drawn from a model-space bone palette that the
    // animation system rewrites every update. The PMeshInstance list is
    // linked after the PWorldMatrix list and points back into its data.
    void visitPalette(Address model, Address list, Address worlds, unsigned worldCount) {
        static_assert(maxMeshInstances < stride);
        for (unsigned i = 0; i < maxLists; ++i) {
            list = at(list);
            if (!list || at(list, 0x10) != model + 4)
                return;
            if (at(list, 0x14) == base_ + xd::meshInstanceType)
                break;
            if (i + 1 == maxLists)
                return;
        }
        const auto instances = at(list, 0x18);
        const auto instanceCount = at(list, 0x28);
        if (!instances || !instanceCount || instanceCount > maxMeshInstances)
            return;
        const auto worldBytes = worldCount * sizeof(World);
        for (unsigned k = 0; k < instanceCount; ++k) {
            const auto instance = instances + k * meshInstanceSize;
            const auto world = at(instance, 4);
            if (world < worlds || world - worlds >= worldBytes || (world - worlds) % sizeof(World) != 0)
                continue;
            const auto count = at(instance, 8);
            const auto palette = at(instance, 0xc);
            if (palette && count && count <= 256) {
                palettes_.visit(model + k, reinterpret_cast<Mat4*>(palette), count);
                if (skinFrameCount_ < maxSkinned)
                    skinFrames_[skinFrameCount_++] =
                        reinterpret_cast<std::uint32_t*>(instance + meshInstanceFrame);
            }
        }
    }

public:
    // Sample this update and pair it with the previous one. Writes nothing.
    void prepare(Address base, bool continuous) {
        restore();
        base_ = base;
        skinFrameCount_ = 0;
        const auto primary = base + xd::camera;
        const auto mirror = base + xd::mirrorCamera;
        const bool camerasValid = at(base + xd::cameraPtr) == primary &&
                                  at(base + xd::mirrorCameraPtr) == mirror &&
                                  at(primary) == base + xd::cameraVtable &&
                                  at(mirror) == base + xd::cameraVtable;
        cameras_.begin(continuous && camerasValid);
        models_.begin(continuous && camerasValid);
        palettes_.begin(continuous && camerasValid);
        if (camerasValid) {
            cameras_.visit(primary, reinterpret_cast<World*>(primary + 4), 1);
            cameras_.visit(mirror, reinterpret_cast<World*>(mirror + 4), 1);
            visitModels(base);
        }
    }

    unsigned cameras() const { return cameras_.changed(); }
    unsigned models() const { return models_.objects(); }
    unsigned changed() const { return models_.changed(); }
    unsigned palettes() const { return palettes_.objects(); }
    unsigned bones() const { return palettes_.changed(); }
    unsigned writes() const { return cameras_.writes() + models_.writes() + palettes_.writes(); }

    // Show the scene at fraction t between the previous and this update.
    // On stages with a water reflection pass (Grand Canyon, Alcatraz), the
    // reflection submit inside drawMission already stamps each PMeshInstance's
    // last-skinned frame at alpha=1 before we apply(t), which makes Phyre skip
    // re-skinning on the main pass. Clear any matching stamp so the main pass
    // skins from the interpolated poses.
    void apply(float t) {
        cameras_.apply(t);
        models_.apply(t);
        palettes_.apply(t);
        if (base_ && skinFrameCount_ && (models_.writes() || palettes_.writes())) {
            const auto frame = *reinterpret_cast<const volatile std::uint32_t*>(base_ + xd::renderFrame);
            for (unsigned i = 0; i < skinFrameCount_; ++i) {
                auto* stamp = skinFrames_[i];
                if (*stamp == frame)
                    *stamp = frame - 1;
            }
        }
    }

    void restore() {
        palettes_.restore();
        models_.restore();
        cameras_.restore();
    }
};

} // namespace iron
