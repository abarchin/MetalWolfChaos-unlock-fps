// SPDX-License-Identifier: GPL-3.0-only
#include "build_4390642.h"
#include "timing.h"
#include "hud.h"
#include "menu.h"
#include "renderer.h"
#include "schedule.h"
#include "settings.h"

#include <windows.h>
#include <intrin.h>
#include <bcrypt.h>
#include <timeapi.h>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <iterator>

#ifndef IRON_VERSION
#define IRON_VERSION "v1.0.2"
#endif

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

static_assert(sizeof(void*) == 4, "Build for Win32 (x86), not x64.");

namespace iron {

namespace {

using Present = int(__thiscall*)(void*, DWORD, DWORD, DWORD, DWORD);

// Files next to wilson.exe. The log starts fresh on every launch.
constexpr wchar_t iniName[] = L"MetalWolfChaos-unlock-fps.ini";
constexpr wchar_t logName[] = L"MetalWolfChaos-unlock-fps.log";
constexpr wchar_t section[] = L"UnlockFps";
static_assert(std::size(iniName) <= std::size(logName));

std::uintptr_t base;
Present present;
Controller timing;
Renderer renderer;
Eye eye;
Markers markers;
Rewind<8192> drawState;
FrameClock frameClock;
bool diagnostics;
wchar_t logPath[MAX_PATH];
wchar_t iniPath[MAX_PATH];
int rate = defaultRate;
int savedRate = defaultRate;
LARGE_INTEGER frequency;
HANDLE timer;

// Rendering a frame runs the instance pass again; never exceed one more
// frame than the grid holds for the fastest rate.
constexpr unsigned maxFrames = maxRate / 30 + 1;

template<class T>
volatile T& field(std::uintptr_t offset) {
    return *reinterpret_cast<volatile T*>(base + offset);
}

} // namespace

void logLine(const char* fmt, ...) {
    SYSTEMTIME now{};
    GetLocalTime(&now);
    char text[512];
    const int prefix = sprintf_s(text, "%02u:%02u:%02u.%03u [unlock-fps] ",
                                 now.wHour, now.wMinute, now.wSecond, now.wMilliseconds);
    va_list args;
    va_start(args, fmt);
    vsnprintf_s(text + prefix, sizeof(text) - prefix, _TRUNCATE, fmt, args);
    va_end(args);
    OutputDebugStringA(text);
    HANDLE file = CreateFileW(logPath, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        DWORD written;
        WriteFile(file, text, static_cast<DWORD>(std::strlen(text)), &written, nullptr);
        CloseHandle(file);
    }
}

int frameRate() { return rate; }

void setFrameRate(int value) { rate = clampRate(value); }

void saveFrameRate() {
    if (rate == savedRate)
        return;
    wchar_t text[16];
    swprintf_s(text, L"%d", rate);
    if (WritePrivateProfileStringW(section, L"FrameRate", text, iniPath)) {
        savedRate = rate;
        logLine("FrameRate=%d saved.\r\n", rate);
    } else {
        logLine("Could not save FrameRate=%d (error %lu).\r\n", rate, GetLastError());
    }
}

namespace {

// Hash the file, not relocated or mutable pages in the running process.
bool supportedFile(const wchar_t* path) {
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
                              nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return false;
    LARGE_INTEGER size{};
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    bool ok = GetFileSizeEx(file, &size) && size.QuadPart == xd::fileSize &&
              BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0 &&
              BCryptCreateHash(alg, &hash, nullptr, 0, nullptr, 0, 0) >= 0;
    BYTE block[16384];
    DWORD read = 0;
    while (ok) {
        ok = ReadFile(file, block, sizeof(block), &read, nullptr) != FALSE;
        if (!ok || !read)
            break;
        ok = BCryptHashData(hash, block, read, 0) >= 0;
    }
    BYTE digest[sizeof(xd::sha256)]{};
    ok = ok && BCryptFinishHash(hash, digest, sizeof(digest), 0) >= 0 &&
         std::memcmp(digest, xd::sha256, sizeof(digest)) == 0;
    if (hash)
        BCryptDestroyHash(hash);
    if (alg)
        BCryptCloseAlgorithmProvider(alg, 0);
    CloseHandle(file);
    return ok;
}

const char* label(Mode mode) {
    switch (mode) {
    case Mode::stock30: return "stock";
    case Mode::interpolated: return "interpolated";
    case Mode::movie: return "movie";
    case Mode::external: return "external";
    }
    return "unknown";
}

double seconds() {
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return static_cast<double>(now.QuadPart) / static_cast<double>(frequency.QuadPart);
}

// Sleep on a high-resolution timer until about a millisecond before the
// target, then yield. Never returns early.
void waitUntil(double target) {
    for (;;) {
        const double remaining = target - seconds();
        if (remaining <= 0.0)
            return;
        if (remaining > 0.0015) {
            LARGE_INTEGER due;
            due.QuadPart = -static_cast<LONGLONG>((remaining - 0.001) * 1.0e7);
            if (timer && SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE))
                WaitForSingleObject(timer, 50);
            else
                Sleep(1);
        } else if (remaining > 0.0002) {
            SwitchToThread();
        } else {
            YieldProcessor();
        }
    }
}

// Reading the game's scene graph and writing poses must never take the
// game down. A fault disables interpolation until the next clean update.
bool guardedPrepare(bool continuous) {
    __try {
        renderer.prepare(base, continuous);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool guardedApply(float t) {
    __try {
        renderer.apply(t);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool guardedRestore() {
    __try {
        renderer.restore();
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

struct Sample {
    DWORD frames;
    DWORD history;
    ULONGLONG draws;
    float clock;
    ULONGLONG time;
    bool scripted;
};

// Displayed frame statistics for the diagnostic log.
struct Pacing {
    double sum = 0, min = 1e9, max = 0;
    unsigned count = 0, late = 0, skipped = 0, updates = 0, restarts = 0, faults = 0;
    double build = 0, wait = 0;
    void add(double ms, double expected) {
        sum += ms;
        min = ms < min ? ms : min;
        max = ms > max ? ms : max;
        late += ms > expected * 1.5;
        ++count;
    }
    double mean() const { return count ? sum / count : 0.0; }
};
Pacing pacing;

void report(const Sample& now, Mode mode, Timing live, bool continuous) {
    static Sample start{};
    static Mode lastMode = Mode::stock30;
    static int lastRate = 0;
    static unsigned iterations, cameras, objects, changed, palettes, bones;
    if (!continuous || lastMode != mode || lastRate != rate) {
        if (lastMode != mode || lastRate != rate)
            logLine("mission mode=%s rate=%d enabled=%d limit=%.3f step=%.2f scripted=%d\r\n",
                    label(mode), rate, timing.enabled(), live.fps, live.step, now.scripted);
        lastMode = mode;
        lastRate = rate;
        start = now;
        iterations = cameras = objects = changed = palettes = bones = 0;
        pacing = Pacing{};
    } else if (diagnostics && now.time - start.time >= 2000) {
        const double scale = 1000.0 / static_cast<double>(now.time - start.time);
        logLine("mode=%s rate=%d engine_fps=%.2f loop_hz=%.2f history_hz=%.2f clock_hz=%.2f "
                "play_hz=%.2f mission_clock=%.2f scripted=%d models=%u matrices=%u palettes=%u "
                "bones=%u cameras=%u\r\n", label(mode), rate, (now.frames - start.frames) * scale,
                iterations * scale, (now.history - start.history) * scale,
                (now.clock - start.clock) * scale, static_cast<double>(now.draws - start.draws) * scale,
                now.clock, now.scripted, objects / (iterations ? iterations : 1),
                changed / (iterations ? iterations : 1), palettes / (iterations ? iterations : 1),
                bones / (iterations ? iterations : 1), cameras);
        if (pacing.count)
            logLine("pacing frames=%u per_update=%.2f interval mean=%.3f min=%.3f max=%.3f ms "
                    "late=%u skipped=%u restarts=%u faults=%u build=%.3f wait=%.3f ms/frame\r\n",
                    pacing.count, static_cast<double>(pacing.count) / (pacing.updates ? pacing.updates : 1),
                    pacing.mean(), pacing.min, pacing.max, pacing.late, pacing.skipped,
                    pacing.restarts, pacing.faults, pacing.build / pacing.count,
                    pacing.wait / pacing.count);
        pacing = Pacing{};
        start = now;
        iterations = cameras = objects = changed = palettes = bones = 0;
    }
    ++iterations;
    if (mode == Mode::interpolated) {
        cameras += renderer.cameras() != 0;
        objects += renderer.models();
        changed += renderer.changed();
        palettes += renderer.palettes();
        bones += renderer.bones();
    }
}

// Smoothed CPU cost of building one frame, so a frame is aimed at a slot
// it can still make.
struct Cost {
    double value = 0.002;
    void add(double sample) {
        sample = sample > 0.03 ? 0.03 : sample;
        value += (sample - value) * 0.1;
    }
};
Cost firstCost, laterCost;

// Decided before the mission is drawn and used until it has been presented.
struct Update {
    bool interpolating = false;
    bool posesValid = false;
    bool continuous = false;
    float fps = 0;
    double begin = 0;
    FrameClock::Frame frame{};
    unsigned flips = 1;
};
Update update;

// While a mission frame is being drawn: which moment it shows, and whether
// it is the first one of this update.
enum class Drawing { no, first, again };
Drawing drawing = Drawing::no;

using Project = Vec3*(__stdcall*)(Vec3*, const Vec3*, const void*, const void*, const void*, const void*);

// D3DXVec3Project for the HUD, at the moment being shown.
Vec3* __stdcall project(Vec3* out, const Vec3* in, const void* viewport, const void* projection,
                        const void* view, const void* world) {
    Vec3 point;
    if (drawing != Drawing::no && in) {
        const auto site = reinterpret_cast<std::uintptr_t>(_ReturnAddress());
        if (drawing == Drawing::first)
            markers.record(site, *in);
        point = markers.at(site, *in, update.frame.alpha);
        in = &point;
    }
    return field<Project>(xd::projectSlot)(out, in, viewport, projection, view, world);
}

void drawMission() { reinterpret_cast<void(__cdecl*)()>(base + xd::drawMission)(); }

void rebuildScene() {
    // The normal submit consumes HUD and instance lists. Rebuild them
    // via the mission draw entry only. Parts of it advance on every call:
    // stop the clock and the voices and rewind the rest, or subtitles and
    // radio messages would run faster with every extra frame. Its statistics
    // branch increments once and reports every 30, so keep the extra pass
    // off that edge.
    auto& playTime = field<ULONGLONG>(xd::playTime);
    auto& step = field<float>(xd::timeStep);
    auto& voices = field<BYTE>(xd::voicesEnabled);
    const auto savedTime = playTime;
    const float savedStep = step;
    const BYTE savedVoices = voices;
    if (savedTime % 30 == 29)
        playTime = savedTime - 1;
    step = 0.0f;
    voices = 0;
    drawState.restore();
    drawing = Drawing::again;
    eye.apply(update.frame.alpha);
    drawMission();
    eye.restore();
    drawing = Drawing::no;
    voices = savedVoices;
    step = savedStep;
    playTime = savedTime;
}

// Replaces the call that draws the mission. Choose the mode of this update
// and, when interpolating, draw its first frame at the moment it will show.
void __cdecl missionDraw() {
    static Sample last{};
    const Sample now{field<DWORD>(xd::frameCount), field<DWORD>(xd::historyIndex),
                     field<ULONGLONG>(xd::playTime), field<float>(xd::missionClock),
                     GetTickCount64(), field<BYTE>(xd::scripted) != 0};
    const bool continuous = last.time && now.time - last.time < 200 &&
                            now.frames - last.frames == update.flips &&
                            now.scripted == last.scripted && now.clock >= last.clock;
    const bool movie = field<BYTE>(xd::movieOpen) || field<DWORD>(xd::moviePlaying);
    const bool mission = field<DWORD>(xd::sceneId) == xd::mission && field<BYTE>(xd::inMission) &&
                         !field<BYTE>(xd::paused) &&
                         field<std::uintptr_t>(xd::frameSlot) == base + xd::originalFrame;
    const bool key = (GetAsyncKeyState(VK_F8) & 0x8000) != 0;
    DWORD foregroundPid = 0;
    if (key)
        GetWindowThreadProcessId(GetForegroundWindow(), &foregroundPid);

    const Timing live{field<float>(xd::fpsTarget), field<float>(xd::timeStep)};
    const auto mode = timing.frame(live, mission, movie, foregroundPid == GetCurrentProcessId(), key, rate);
    const bool paired = continuous && update.interpolating && update.posesValid;
    report(now, mode, live, continuous);
    last = now;
    update.interpolating = mode == Mode::interpolated;
    update.continuous = paired;
    update.fps = live.fps;
    update.flips = 1;
    if (!update.interpolating) {
        frameClock.reset();
        drawMission();
        return;
    }

    update.begin = seconds();
    frameClock.begin(update.begin, rate);
    pacing.restarts += frameClock.restarted();
    ++pacing.updates;
    frameClock.next(update.begin + firstCost.value, update.frame); // always shows at least one
    eye.sample(reinterpret_cast<GameCamera*>(base + xd::gameCamera), paired);
    markers.begin(paired);
    drawState.save();
    drawing = Drawing::first;
    eye.apply(update.frame.alpha);
    drawMission();
    eye.restore();
    drawing = Drawing::no;
}

// Only the mission's final display call passes here. The other callers
// (including menus, movies, loading and pause) continue through XD directly.
// The stock callee (submit, then flip) receives this in ECX, pops 16 bytes
// and returns zero.
int __fastcall missionPresent(void* device, void*, DWORD a, DWORD b, DWORD c, DWORD d) {
    if (!update.interpolating)
        return present(device, a, b, c, d);
    update.posesValid = guardedPrepare(update.continuous);
    pacing.faults += !update.posesValid;

    // Each frame: rebuild the instance lists (except for the first, which
    // missionDraw just built), pose the scene at its alpha, submit, put the
    // poses back, wait for its slot and flip. The engine limiter is off
    // (target 0) during these flips and restored afterwards.
    static double lastFlip = 0;
    auto& fps = field<float>(xd::fpsTarget);
    const unsigned expected = static_cast<unsigned>(rate / 30);
    fps = 0.0f;
    unsigned flips = 0;
    bool stopped = false;
    do {
        const double begin = flips ? seconds() : update.begin;
        if (flips)
            rebuildScene();
        if (update.posesValid && update.frame.alpha < 1.0f)
            update.posesValid = guardedApply(update.frame.alpha);
        reinterpret_cast<void(__cdecl*)()>(base + xd::submitScene)();
        update.posesValid = guardedRestore() && update.posesValid;
        const double built = seconds();
        (flips ? laterCost : firstCost).add(built - begin);
        waitUntil(update.frame.time);
        const double flipped = seconds();
        pacing.build += (built - begin) * 1000.0;
        pacing.wait += (flipped - built) * 1000.0;
        stopped = reinterpret_cast<bool(__cdecl*)()>(base + xd::flip)();
        const double shown = seconds();
        if (lastFlip > 0 && update.continuous && !frameClock.restarted())
            pacing.add((shown - lastFlip) * 1000.0, 1000.0 / rate);
        lastFlip = shown;
        ++flips;
    } while (!stopped && flips < maxFrames &&
             frameClock.next(seconds() + laterCost.value, update.frame));
    pacing.skipped += flips < expected ? expected - flips : 0;
    if (fps == 0.0f)
        fps = update.fps;
    update.flips = flips;

    // Aiming and culling in the next update read the view that was drawn
    // last. Leave the one of this update behind, like a stock frame.
    if (eye.moving()) {
        reinterpret_cast<void(__cdecl*)()>(base + xd::setupView)();
        reinterpret_cast<void(__cdecl*)(void*)>(base + xd::setupTransforms)(
            reinterpret_cast<void*>(base + xd::gameCamera + offsetof(GameCamera, view)));
    }
    return 0;
}

struct Patch {
    std::uintptr_t site;
    BYTE opcode; // call or jmp, rel32
    BYTE expected[5];
    const void* target;
};

bool apply(const Patch& patch) {
    auto* code = reinterpret_cast<BYTE*>(base + patch.site);
    DWORD old = 0, previous = 0;
    if (!VirtualProtect(code, sizeof(patch.expected), PAGE_EXECUTE_READWRITE, &old))
        return false;
    const auto delta = reinterpret_cast<std::uintptr_t>(patch.target) -
                       (base + patch.site + sizeof(patch.expected));
    code[0] = patch.opcode;
    std::memcpy(code + 1, &delta, sizeof(delta));
    if (!VirtualProtect(code, sizeof(patch.expected), old, &previous))
        logLine("Could not restore a page protection.\r\n");
    FlushInstructionCache(GetCurrentProcess(), code, sizeof(patch.expected));
    return true;
}

bool initialize() {
    wchar_t path[MAX_PATH]{};
    const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (!n || n >= MAX_PATH)
        return false;
    auto* name = std::wcsrchr(path, L'\\');
    if (!name || _wcsicmp(name + 1, L"wilson.exe") != 0)
        return false;
    const auto prefix = static_cast<size_t>(name + 1 - path);
    if (prefix + std::size(logName) > MAX_PATH)
        return false;
    wcsncpy_s(logPath, path, prefix);
    wcscat_s(logPath, logName);
    HANDLE log = CreateFileW(logPath, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                             CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (log != INVALID_HANDLE_VALUE)
        CloseHandle(log);

    if (!supportedFile(path)) {
        logLine("Unsupported wilson.exe: only the Steam release (build 4390642) is supported. "
                "The game keeps its stock 30 FPS.\r\n");
        return false;
    }
    base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(base + dos->e_lfanew);
    if (nt->OptionalHeader.SizeOfImage != xd::imageSize ||
        field<std::uintptr_t>(xd::appGlobal) != base + xd::application ||
        field<std::uintptr_t>(xd::application) != base + xd::appVtable ||
        field<float>(xd::fpsTarget) != stock.fps || field<float>(xd::timeStep) != stock.step) {
        logLine("Unexpected application or timing state, leaving timing untouched.\r\n");
        return false;
    }

    wcscpy_s(name + 1, MAX_PATH - prefix, iniName);
    wcscpy_s(iniPath, path);
    timing = Controller(GetPrivateProfileIntW(section, L"Enabled", 1, path) != 0);
    diagnostics = GetPrivateProfileIntW(section, L"Diagnostics", 0, path) != 0;
    rate = savedRate = clampRate(static_cast<int>(
        GetPrivateProfileIntW(section, L"FrameRate", defaultRate, path)));
    present = reinterpret_cast<Present>(base + xd::present);
    QueryPerformanceFrequency(&frequency);
    // Windows 10 1803+. Elsewhere use a 1 ms system timer resolution.
    timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                   TIMER_ALL_ACCESS);
    const bool precise = timer != nullptr;
    if (!precise) {
        timeBeginPeriod(1);
        timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    }

    bool room = drawState.add(reinterpret_cast<void*>(base + xd::reticle), xd::reticleSize) &&
                drawState.add(reinterpret_cast<void*>(base + xd::random), xd::randomSize);
    for (unsigned i = 0; i < xd::portraitCount; ++i)
        room = room && drawState.add(reinterpret_cast<void*>(base + xd::portraits +
                                                             i * xd::portraitStride + xd::portraitState),
                                     xd::portraitStateSize);

    // DirectInput is initialized on the main thread, before the first
    // mission. Check the original code and its targets again in memory.
    const auto projectSlot = base + xd::projectSlot;
    Patch patches[] = {
        {xd::projectStub, 0xe9, {0xff, 0x25}, &project},
        {xd::drawCall, 0xe8, {0xe8, 0xe7, 0x02, 0x00, 0x00}, &missionDraw},
        {xd::missionCall, 0xe8, {0xe8, 0xdf, 0x03, 0x11, 0x00}, &missionPresent},
    };
    static_assert(xd::drawCall + 5 + 0x2e7 == xd::drawMission);
    static_assert(xd::missionCall + 5 + 0x1103df == xd::present);
    std::memcpy(patches[0].expected + 2, &projectSlot, 3); // low bytes of the slot address
    bool known = room && field<std::uintptr_t>(xd::frameSlot) == base + xd::originalFrame;
    for (const auto& patch : patches)
        known = known && std::memcmp(reinterpret_cast<const void*>(base + patch.site), patch.expected,
                                     sizeof(patch.expected)) == 0;
    if (!known) {
        logLine("Mission display code or frame callback changed. Staying at stock timing.\r\n");
        return false;
    }
    // Each one works alone; missionPresent does nothing without missionDraw.
    for (const auto& patch : patches) {
        if (!apply(patch)) {
            logLine("Mission display code is read-only. Staying at stock timing.\r\n");
            return false;
        }
    }
    const bool menu = menu::install(base);
    logLine("MetalWolfChaos-unlock-fps " IRON_VERSION ", Steam 4390642 verified. Mission "
            "interpolation at FrameRate=%d, F8 toggles 30 in gameplay. Enabled=%d "
            "Diagnostics=%d GraphicsMenu=%d PreciseTimer=%d\r\n",
            rate, timing.enabled(), diagnostics, menu, precise);
    return true;
}

} // namespace

void install() {
    static const bool installed = initialize();
    (void)installed;
}

} // namespace iron
