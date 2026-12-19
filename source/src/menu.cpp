// SPDX-License-Identifier: GPL-3.0-only
#include "menu.h"
#include "schedule.h"
#include "settings.h"

#include <windows.h>
#include <cstring>
#include <utility>

// Options > Graphics (scene 315) keeps its rows in a fixed layout: rows 0-5
// are settings (3-5 only with CUSTOM quality), 6 is DEFAULT and 7 RETURN.
// The FRAME RATE row is drawn by the mod one slot below the last visible
// setting. While it is selected the game's own selection is parked on 8,
// which hides every other row's arrows, and the mod handles the input. The
// game would look up item 8 for the selection light and find RETURN, so the
// light is drawn by the mod as well.
namespace iron::menu {
namespace {

std::uintptr_t base;

namespace at {
// Graphics screen state.
constexpr std::uintptr_t selected = 0x27febac;  // int, 0..7
constexpr std::uintptr_t state = 0x27feba8;     // short, 2 = accepting input
constexpr std::uintptr_t items = 0x27febb4;     // 8 layout handles
constexpr std::uintptr_t dragging = 0x27febf0;  // brightness gauge drag
constexpr std::uintptr_t settings = 0x98c2d0;   // graphics settings object

// Values captured when the screen opened, compared on BACK.
constexpr std::uintptr_t savedBrightness = 0x27febe0;
constexpr std::uintptr_t savedBlur = 0x27febe4;
constexpr std::uintptr_t savedQuality = 0x27febe1;
constexpr std::uintptr_t savedShadow = 0x27febe8;
constexpr std::uintptr_t savedDof = 0x27febec;
constexpr std::uintptr_t savedSsao = 0x27febe2;
constexpr std::uintptr_t getBrightness = 0x11dc50;
constexpr std::uintptr_t getBlur = 0x11dcb0;
constexpr std::uintptr_t getPresetQuality = 0x11dce0; // nonzero unless CUSTOM
constexpr std::uintptr_t getShadow = 0x11dd10;
constexpr std::uintptr_t getDof = 0x11dc80;
constexpr std::uintptr_t getSsao = 0x11dda0;

// Patched calls and callback registrations, with their stock targets.
constexpr std::uintptr_t inputCall = 0x1ebcab, input = 0x1ec1a0;
constexpr std::uintptr_t defaultsCall = 0x1ebccf, defaults = 0x1ec030;
constexpr std::uintptr_t openedCall = 0x1ebf14, arrows = 0x1ed280;
constexpr std::uintptr_t leaveCalls[] = {0x1ece2b, 0x1ecf1e, 0x1ebd00, 0x1ebd34};
constexpr std::uintptr_t leave = 0x1ecf50;
constexpr std::uintptr_t itemPush = 0x1ebf67, item = 0x1ed110;
constexpr std::uintptr_t selectPush = 0x1ebf89, select = 0x1ed0a0;
constexpr std::uintptr_t helpPush = 0x1ebf9e, help = 0x1ed8d0;
constexpr std::uintptr_t lightPush = 0x1ebfdf, light = 0x1ec100;

// Input.
constexpr std::uintptr_t mouse = 0x0418e0, mouseUpdate = 0x041b40, mouseHit = 0x041970;
constexpr std::uintptr_t mouseMoved = 0x1e7f10, mouseButton = 0x290710, mouseCancel = 0x041a90;
constexpr std::uintptr_t hoveredItem = 0x1e5c90;
constexpr std::uintptr_t upHeld = 0x1e5d80, upRepeat = 0x1e0e10;
constexpr std::uintptr_t downHeld = 0x1e5d70, downRepeat = 0x1e0da0;
constexpr std::uintptr_t leftPressed = 0x1e6c10, rightPressed = 0x1e6c20, pressed = 0x2712f0;

// Output.
constexpr std::uintptr_t sound = 0x26fb10, dialog = 0x20b1a0;
constexpr std::uintptr_t texture = 0x211f20, namedTexture = 0x211f40, element = 0x20d620;
constexpr std::uintptr_t sprite = 0x213c80, indexedSprite = 0x213b40;
constexpr std::uintptr_t line = 0x2b7fa0, text = 0x213210, number = 0x213630;
} // namespace at

constexpr int rowSpacing = 35;
constexpr int parked = 8;
constexpr unsigned confirm = 0x110, cancel = 0x220;
constexpr int cursorSound = 0xf, backSound = 0x11;

template<class T>
T& var(std::uintptr_t rva) { return *reinterpret_cast<T*>(base + rva); }

template<class F>
F fn(std::uintptr_t rva) { return reinterpret_cast<F>(base + rva); }

void* settingsObject() { return var<void*>(at::settings); }

unsigned char setting(std::uintptr_t getter) {
    return fn<unsigned char(__thiscall*)(void*)>(getter)(settingsObject());
}

bool presetQuality() { return setting(at::getPresetQuality) != 0; }
int lastRow() { return presetQuality() ? 2 : 5; }
bool hidden(int row) { return presetQuality() && row >= 3 && row <= 5; }

void play(int id) { fn<void(__cdecl*)(int)>(at::sound)(id); }

void* mouse() { return fn<void*(__cdecl*)()>(at::mouse)(); }
bool hit(void* m, const short* rect) {
    return fn<bool(__thiscall*)(void*, const short*)>(at::mouseHit)(m, rect);
}
bool moved(void* m) { return fn<bool(__thiscall*)(void*)>(at::mouseMoved)(m); }
int button(void* m) { return fn<int(__thiscall*)(void*)>(at::mouseButton)(m); }
bool mouseBack(void* m) { return fn<bool(__thiscall*)(void*)>(at::mouseCancel)(m); }
bool leftPressed() { return fn<bool(__cdecl*)()>(at::leftPressed)(); }
bool rightPressed() { return fn<bool(__cdecl*)()>(at::rightPressed)(); }
bool up() { return fn<bool(__cdecl*)()>(at::upHeld)() && fn<bool(__cdecl*)()>(at::upRepeat)(); }
bool down() { return fn<bool(__cdecl*)()>(at::downHeld)() && fn<bool(__cdecl*)()>(at::downRepeat)(); }

const short* element(const char* name) {
    return fn<const short*(__cdecl*)(const char*)>(at::element)(name);
}

struct Rect {
    short x0, y0, x1, y1;
};

// The row box, one slot below the last visible setting.
bool rowRect(Rect& out) {
    const short* anchor = element(presetQuality() ? "ITEM_QUALITY" : "ITEM_DOF");
    if (!anchor)
        return false;
    out = {anchor[0], static_cast<short>(anchor[1] + rowSpacing), anchor[2],
           static_cast<short>(anchor[3] + rowSpacing)};
    return true;
}

// Value column geometry, matching the QUALITY row's arrows and values.
Rect leftArrow(const Rect& row) { return {315, short(row.y0 + 6), 335, short(row.y0 + 26)}; }
Rect rightArrow(const Rect& row) { return {495, short(row.y0 + 6), 515, short(row.y0 + 26)}; }
Rect valueArea(const Rect& row) { return {342, short(row.y0 + 2), 486, short(row.y1 - 2)}; }

bool active;
int openedRate = defaultRate;

void refreshArrows() { fn<void(__cdecl*)()>(at::arrows)(); }

void activate() {
    active = true;
    var<int>(at::selected) = parked;
    refreshArrows();
}

void deactivate(int row) {
    active = false;
    var<int>(at::selected) = row;
    refreshArrows();
}

bool settingsChanged() {
    return setting(at::getBrightness) != var<unsigned char>(at::savedBrightness) ||
           setting(at::getBlur) != var<unsigned>(at::savedBlur) ||
           setting(at::getPresetQuality) != var<unsigned char>(at::savedQuality) ||
           setting(at::getShadow) != var<unsigned>(at::savedShadow) ||
           setting(at::getDof) != var<unsigned>(at::savedDof) ||
           setting(at::getSsao) != var<unsigned char>(at::savedSsao);
}

void __cdecl leaveScreen(int save);

// Same as the stock BACK branch: ask before discarding changed game
// settings, otherwise leave keeping everything (the frame rate included).
void back() {
    deactivate(7);
    var<unsigned char>(at::dragging) = 0;
    play(backSound);
    if (settingsChanged()) {
        fn<void(__cdecl*)(int, int, int, int)>(at::dialog)(1, 0x1c6, 0x2134, 0x2135);
        var<short>(at::state) = 5;
    } else {
        leaveScreen(1);
    }
}

void change(int rate) {
    if (rate == frameRate())
        return;
    setFrameRate(rate);
    play(cursorSound);
}

void activeInput() {
    void* m = mouse();
    fn<void(__thiscall*)(void*)>(at::mouseUpdate)(m);
    Rect row{};
    if (!rowRect(row)) {
        deactivate(lastRow());
        return;
    }
    if ((fn<unsigned(__cdecl*)()>(at::pressed)() & cancel) || mouseBack(m)) {
        back();
        return;
    }
    const Rect box{row.x0, row.y0, static_cast<short>(row.x1 + 14), row.y1};
    const Rect value = valueArea(row);
    const bool overRow = hit(m, &box.x0) || hit(m, &value.x0);
    if (moved(m) && !overRow) {
        const int hovered = fn<int(__thiscall*)(void*, void*, unsigned, bool)>(at::hoveredItem)(
            m, &var<void*>(at::items), 8, true);
        if (hovered >= 0 && hovered < 8 && !hidden(hovered)) {
            deactivate(hovered);
            play(cursorSound);
            return;
        }
    }
    if (up()) {
        deactivate(lastRow());
        play(cursorSound);
        return;
    }
    if (down()) {
        deactivate(6);
        play(cursorSound);
        return;
    }

    const int rate = frameRate();
    const bool clicked = button(m) == 3;
    const Rect l = leftArrow(row), r = rightArrow(row);
    if (leftPressed() || (clicked && hit(m, &l.x0)))
        change(stepRate(rate, -1));
    else if (rightPressed() || (clicked && hit(m, &r.x0)))
        change(stepRate(rate, 1));
    else if ((fn<unsigned(__cdecl*)()>(at::pressed)() & confirm) || (clicked && overRow))
        change(rate < maxRate ? stepRate(rate, 1) : minRate);
    refreshArrows();
}

void __cdecl graphicsInput() {
    if (active) {
        activeInput();
        return;
    }
    // Enter the row from the last setting (down), DEFAULT (up) or by
    // moving the mouse onto it. The mouse state is from the last update.
    int& selected = var<int>(at::selected);
    Rect row{};
    if (!var<unsigned char>(at::dragging) && rowRect(row)) {
        void* m = mouse();
        const Rect box{row.x0, row.y0, static_cast<short>(row.x1 + 14), row.y1};
        const Rect value = valueArea(row);
        const bool keyboard = (selected == lastRow() && down()) || (selected == 6 && up());
        if (keyboard || (moved(m) && (hit(m, &box.x0) || hit(m, &value.x0)))) {
            activate();
            play(cursorSound);
            return;
        }
    }
    fn<void(__cdecl*)()>(at::input)();
}

void __cdecl screenOpened() {
    active = false;
    openedRate = frameRate();
    refreshArrows();
}

void __cdecl resetDefaults() {
    fn<void(__cdecl*)()>(at::defaults)();
    setFrameRate(defaultRate);
}

void __cdecl leaveScreen(int save) {
    if (save)
        saveFrameRate();
    else
        setFrameRate(openedRate);
    active = false;
    fn<void(__cdecl*)(int)>(at::leave)(save);
}

void label(const Rect& box, bool selected) {
    Rect area{static_cast<short>(box.x0 + 6), static_cast<short>(box.y0 + 8), box.x1,
              static_cast<short>(box.y0 + 24)};
    fn<void(__cdecl*)(const char*, const short*, int, unsigned, int, int, int, float)>(at::text)(
        "FRAME RATE", &area.x0, 13, selected ? 0xffffffffu : 0xff5e5e5eu, 0, 0, 0, 0.0f);
}

void arrow(const Rect& where, bool flip) {
    const short* prim = element("L_CSR_QUALITY");
    if (!prim)
        return;
    const auto* bytes = reinterpret_cast<const unsigned char*>(prim);
    short uv[4] = {prim[4], prim[5], prim[6], prim[7]};
    // The arrow sprite points right; the layout mirrors it for the left one.
    if (flip)
        std::swap(uv[0], uv[2]);
    constexpr int blends[] = {1, 2, 4, 5};
    unsigned color;
    std::memcpy(&color, bytes + 0x14, sizeof(color));
    fn<void(__cdecl*)(int, const short*, const short*, unsigned, int, unsigned)>(at::indexedSprite)(
        static_cast<unsigned short>(prim[8]), &where.x0, uv, color, blends[bytes[0x13] & 3], 0x22205);
}

void drawRow(const short* quality) {
    Rect row{};
    if (!rowRect(row))
        return;
    const int shift = active ? 14 : 0;
    const int box[4] = {row.x0 + shift, row.y0, row.x1 + shift, row.y1};
    constexpr int blank[4] = {35, 449, 206, 481}; // empty box below the row labels
    const int middle = (row.y0 + row.y1) / 2;
    const unsigned rail = active ? 0xffc0c0c0 : 0xff393939;
    fn<void(__cdecl*)(int, int, int, int, unsigned, unsigned, int, float)>(at::line)(
        box[0], middle, 24, middle, rail, rail, 1, 3.0f);
    const int handle = fn<int(__cdecl*)(int)>(at::texture)(static_cast<unsigned short>(quality[8]));
    fn<void(__cdecl*)(int, const int*, const int*, unsigned, int, unsigned)>(at::sprite)(
        handle, box, blank, active ? 0xffffffffu : 0xff4c4c4cu, 2, 0x22205);
    label({short(box[0]), short(box[1]), short(box[2]), short(box[3])}, active);

    const int rate = frameRate();
    const int digits = fn<int(__cdecl*)(const char*)>(at::namedTexture)("900_03");
    if (digits)
        fn<void(__cdecl*)(int, int, int, int, int, int, int, int, float)>(at::number)(
            digits, 0x10, 369, row.y0 + 8, 3, rate, 0, -1, 1.0f);
    Rect fps{421, short(row.y0 + 9), 486, short(row.y0 + 25)};
    fn<void(__cdecl*)(const char*, const short*, int, unsigned, int, int, int, float)>(at::text)(
        "FPS", &fps.x0, 13, 0xffffffffu, 0, 0, 0, 0.0f);
    if (active && rate > minRate)
        arrow(leftArrow(row), true);
    if (active && rate < maxRate)
        arrow(rightArrow(row), false);
}

void __cdecl drawItem(void* record, const short* prim, int index) {
    fn<void(__cdecl*)(void*, const short*, int)>(at::item)(record, prim, index);
    // QUALITY is always visible and shares the row texture.
    if (index == 2 && prim)
        drawRow(prim);
}

// ITEM_SELECT is the frame that follows the selected row.
void __cdecl placeSelection(void* record, short* rect) {
    Rect row{};
    if (!active || !rowRect(row)) {
        fn<void(__cdecl*)(void*, short*)>(at::select)(record, rect);
        return;
    }
    const short width = static_cast<short>(rect[2] - rect[0]);
    rect[0] = static_cast<short>(row.x0 + 14);
    rect[1] = row.y0;
    rect[2] = static_cast<short>(rect[0] + width);
    rect[3] = row.y1;
}

void __cdecl drawHelp(void* record, const short* rect) {
    if (!active) {
        fn<void(__cdecl*)(void*, const short*)>(at::help)(record, rect);
        return;
    }
    fn<void(__cdecl*)(const char*, const short*, int, unsigned, int, int, int, float)>(at::text)(
        "Frame rate: 30/60/90/120/144/165/240/360/480.", rect, 0x10, 0xffc0c0c0u, 0, 0, 0,
        0.0f);
}

// SELECTION_LIGHT is the green glow over the selected row.
void __cdecl drawLight(void* record, const short* prim) {
    Rect row{};
    if (!active || !rowRect(row)) {
        fn<void(__cdecl*)(void*, const short*)>(at::light)(record, prim);
        return;
    }
    const auto* bytes = reinterpret_cast<const unsigned char*>(prim);
    const Rect box{short(row.x0 + 14), row.y0, short(row.x1 + 14), row.y1};
    unsigned color;
    std::memcpy(&color, bytes + 0x14, sizeof(color));
    fn<void(__cdecl*)(int, const short*, const short*, unsigned, int, unsigned)>(at::indexedSprite)(
        static_cast<unsigned short>(prim[8]), &box.x0, prim + 4, color, bytes[0x13], 0x22205);
}

// A CALL rel32 (E8) or PUSH imm32 (68) whose target is checked first.
struct Patch {
    std::uintptr_t rva;
    unsigned char opcode;
    std::uintptr_t stock;
    const void* replacement;
};

std::uintptr_t operand(const Patch& p, std::uintptr_t target) {
    return p.opcode == 0xe8 ? target - (base + p.rva + 5) : target;
}

bool matches(const Patch& p) {
    const auto* code = reinterpret_cast<const unsigned char*>(base + p.rva);
    std::uintptr_t value;
    std::memcpy(&value, code + 1, sizeof(value));
    return code[0] == p.opcode && value == operand(p, base + p.stock);
}

bool write(const Patch& p) {
    auto* code = reinterpret_cast<unsigned char*>(base + p.rva);
    DWORD old = 0;
    if (!VirtualProtect(code, 5, PAGE_EXECUTE_READWRITE, &old))
        return false;
    const auto value = operand(p, reinterpret_cast<std::uintptr_t>(p.replacement));
    std::memcpy(code + 1, &value, sizeof(value));
    VirtualProtect(code, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), code, 5);
    return true;
}

} // namespace

bool install(std::uintptr_t image) {
    base = image;
    const auto to = [](auto* f) { return reinterpret_cast<const void*>(f); };
    const Patch patches[] = {
        {at::inputCall, 0xe8, at::input, to(&graphicsInput)},
        {at::defaultsCall, 0xe8, at::defaults, to(&resetDefaults)},
        {at::openedCall, 0xe8, at::arrows, to(&screenOpened)},
        {at::leaveCalls[0], 0xe8, at::leave, to(&leaveScreen)},
        {at::leaveCalls[1], 0xe8, at::leave, to(&leaveScreen)},
        {at::leaveCalls[2], 0xe8, at::leave, to(&leaveScreen)},
        {at::leaveCalls[3], 0xe8, at::leave, to(&leaveScreen)},
        {at::itemPush, 0x68, at::item, to(&drawItem)},
        {at::selectPush, 0x68, at::select, to(&placeSelection)},
        {at::helpPush, 0x68, at::help, to(&drawHelp)},
        {at::lightPush, 0x68, at::light, to(&drawLight)},
    };
    for (const auto& p : patches) {
        if (!matches(p)) {
            logLine("Graphics menu code differs at +0x%06x. No FRAME RATE row; use FrameRate= "
                    "in MetalWolfChaos-unlock-fps.ini.\r\n", static_cast<unsigned>(p.rva));
            return false;
        }
    }
    for (const auto& p : patches) {
        if (!write(p)) {
            logLine("Could not patch the Graphics menu at +0x%06x.\r\n", static_cast<unsigned>(p.rva));
            return false;
        }
    }
    return true;
}

} // namespace iron::menu
