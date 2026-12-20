// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <cstdint>

namespace iron::xd {

// All addresses are RVAs in the single supported 32-bit Steam executable.
// Observed roles, not original symbols. See docs/timing.md.
inline constexpr std::uint8_t sha256[] = {
    0x12, 0xd4, 0xb3, 0xdb, 0x44, 0xfe, 0x61, 0x57,
    0x27, 0x7f, 0x0b, 0x3f, 0x48, 0x48, 0x62, 0xb6,
    0x74, 0x3b, 0x88, 0x5c, 0x47, 0x00, 0x2a, 0xd3,
    0x57, 0x20, 0xd2, 0xc2, 0xe8, 0x09, 0x46, 0xe2
};
inline constexpr std::uint32_t imageSize = 0x05f0f000; // SizeOfImage, including resources
inline constexpr std::uint32_t fileSize = 9526272;
inline constexpr std::uintptr_t application = 0x98c358;
inline constexpr std::uintptr_t appGlobal = 0x5e9feec;
inline constexpr std::uintptr_t appVtable = 0x5fc56c;
inline constexpr std::uintptr_t renderFrame = application + 0x30c;
inline constexpr std::uintptr_t frameSlot = application + 0xa2c;
inline constexpr std::uintptr_t originalFrame = 0x5252a0;
inline constexpr std::uintptr_t submitScene = 0x07b280;
inline constexpr std::uintptr_t drawMission = 0x1daab0;
inline constexpr std::uintptr_t playTime = 0x98d698;
inline constexpr std::uintptr_t missionCall = 0x1da7dc;
inline constexpr std::uintptr_t drawCall = 0x1da7c4;
inline constexpr std::uintptr_t present = 0x2eabc0;
inline constexpr std::uintptr_t flip = 0x04b100;
inline constexpr std::uintptr_t scene = 0x98cdec;
inline constexpr std::uintptr_t scenePtr = 0xa2496c;
inline constexpr std::uintptr_t modelPool = 0xa2430c;
inline constexpr std::uintptr_t camera = 0xa24b58;
inline constexpr std::uintptr_t mirrorCamera = 0xa24d58;
inline constexpr std::uintptr_t cameraPtr = 0x84873c;
inline constexpr std::uintptr_t mirrorCameraPtr = 0x848740;
inline constexpr std::uintptr_t cameraVtable = 0x7742e8;
inline constexpr std::uintptr_t instanceListName = 0x7562a4;
inline constexpr std::uintptr_t nodeType = 0x5c10538;
inline constexpr std::uintptr_t worldType = 0x5c0fad0;
inline constexpr std::uintptr_t meshInstanceType = 0x5bcbd08;
inline constexpr std::uintptr_t fpsTarget = 0x84808c;
inline constexpr std::uintptr_t timeStep = 0x85684c;
inline constexpr std::uintptr_t moviePlaying = 0x2811fb0;
inline constexpr std::uintptr_t movieOpen = 0x2811fbc;
inline constexpr std::uintptr_t sceneId = 0x27f968c;
inline constexpr std::uint32_t openingMovie = 0x398;

// The game's own camera and the per-view state derived from it at the start
// of a draw. Both functions only copy from the camera and refresh culling.
inline constexpr std::uintptr_t gameCamera = 0x27f9208;
inline constexpr std::uintptr_t setupView = 0x1daa00;
inline constexpr std::uintptr_t setupTransforms = 0x2b82d0;

// World-to-screen projection (D3DXVec3Project) behind every HUD marker:
// a "jmp [projectSlot]" stub.
inline constexpr std::uintptr_t projectStub = 0x001617;
inline constexpr std::uintptr_t projectSlot = 0x85a908;

// State advanced by drawing instead of by the simulation. Subtitles and
// radio voices (0x21b810) count their time there, in units of timeStep,
// and start the voice of a line whose clock is still zero.
inline constexpr std::uintptr_t voicesEnabled = 0x855631;
inline constexpr std::uintptr_t reticle = 0x27f43f8;
inline constexpr std::uint32_t reticleSize = 0x24;
inline constexpr std::uintptr_t portraits = 0x27f16b8;
inline constexpr std::uint32_t portraitStride = 0x1cc;
inline constexpr std::uint32_t portraitCount = 17;
inline constexpr std::uint32_t portraitState = 0x1b4;
inline constexpr std::uint32_t portraitStateSize = 9;
inline constexpr std::uintptr_t random = 0x28e76f8;
inline constexpr std::uint32_t randomSize = 0x1390;

// Read-only observations for the diagnostic log.
inline constexpr std::uintptr_t frameCount = application + 0xc8;
inline constexpr std::uintptr_t inMission = 0xa24996;
inline constexpr std::uintptr_t paused = 0x28d9940;
inline constexpr std::uintptr_t scripted = 0x50ef2c8;
inline constexpr std::uint32_t mission = 590;
inline constexpr std::uintptr_t missionClock = 0x27f91ec;
inline constexpr std::uintptr_t historyIndex = 0x52482a0;
inline constexpr std::uintptr_t startupClock = 0x27fe6dc;
inline constexpr std::uint32_t startup = 110;

} // namespace iron::xd
