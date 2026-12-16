// SPDX-License-Identifier: GPL-3.0-only
#include <windows.h>
#include <unknwn.h>
#include <cwchar>

namespace iron {
void install();
}

using CreateInput = HRESULT(WINAPI*)(HINSTANCE, DWORD, REFIID, void**, IUnknown*);

static CreateInput systemInput() {
    wchar_t path[MAX_PATH]{};
    const UINT n = GetSystemDirectoryW(path, MAX_PATH);
    if (!n || n >= MAX_PATH || wcscat_s(path, L"\\dinput8.dll") != 0)
        return nullptr;
    // Keep the system module loaded for the lifetime of the input objects.
    const auto dll = LoadLibraryW(path);
    if (!dll)
        return nullptr;
    // FARPROC and the concrete API have different signatures.
#pragma warning(suppress: 4191)
    return reinterpret_cast<CreateInput>(GetProcAddress(dll, "DirectInput8Create"));
}

// XD imports just this function. Do the work on its first normal call,
// outside DllMain. Input requests and their results are passed through.
extern "C" HRESULT WINAPI DirectInput8Create(HINSTANCE instance, DWORD version,
                                            REFIID iid, void** output, IUnknown* outer) {
    static const CreateInput create = systemInput();
    if (!create || create == &DirectInput8Create)
        return E_FAIL;
    const HRESULT result = create(instance, version, iid, output, outer);
    if (SUCCEEDED(result) && instance == GetModuleHandleW(nullptr))
        iron::install();
    return result;
}
