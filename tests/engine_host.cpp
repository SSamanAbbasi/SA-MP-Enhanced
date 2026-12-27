#include <windows.h>
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include <cstdio>
#include <cstdint>
#include <cstring>

extern "C" unsigned char fixture_start;

namespace {
constexpr std::uintptr_t sites[] = {0x56191A, 0x561902, 0x561C32, 0x46A036, 0x748D1F,
    0x748D9B, 0x53F417, 0x53D7FD, 0x53EB6E};

int tick(int index, double input) {
    auto entry = sites[index];
    int result{};
    double underneath{};
    __asm {
        fld1
        fld input
        call entry
        mov result, eax
        fstp underneath
    }
    return underneath == 1.0 ? result : -1;
}

int invoke(int index) {
    return reinterpret_cast<int(__cdecl*)()>(sites[index])();
}

__declspec(noinline) bool keeps_sse() {
    auto entry = sites[1];
    unsigned observed{};
    __asm {
        mov eax, 12345678h
        movd xmm1, eax
        fldz
        call entry
        movd observed, xmm1
    }
    return observed == 0x12345678;
}
}

#define CHECK(test) do { if (!(test)) { std::fprintf(stderr, "Line %d failed: %s\n", __LINE__, #test); return 1; } } while (false)

int wmain(int argc, wchar_t** argv) {
    CHECK(argc == 1 || argc == 5 || argc == 6);
    const bool bundled = argc == 1;
    const bool automatic = bundled || argc == 6;
    CHECK(reinterpret_cast<std::uintptr_t>(&fixture_start) == 0x401000);
    unsigned char before[9][5]{};
    for (int i = 0; i < 9; ++i) std::memcpy(before[i], reinterpret_cast<void*>(sites[i]), 5);
    CHECK(tick(0, 0.5) == 17);
    if (!bundled) {
        CHECK(SetEnvironmentVariableW(L"SAMPE_ENGINE_FIXES", L"timers,frames,mouse,d3d9"));
        CHECK(SetEnvironmentVariableW(L"SAMPE_LOCAL_PROFILE", argv[2]));
        SetEnvironmentVariableW(L"SAMPE_WINDOW_FIXES", nullptr);
    }
    WNDCLASSA wc{};
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpfnWndProc = DefWindowProcA;
    wc.lpszClassName = "Grand theft auto San Andreas";
    CHECK(RegisterClassA(&wc));
    auto window = CreateWindowExA(0, wc.lpszClassName, "Fixture", WS_OVERLAPPEDWINDOW,
        0, 0, 100, 100, nullptr, nullptr, wc.hInstance, nullptr);
    CHECK(window);
    if (automatic) {
        IDirectInput8W* input{};
        if (SUCCEEDED(DirectInput8Create(wc.hInstance, DIRECTINPUT_VERSION, IID_IDirectInput8W,
                reinterpret_cast<void**>(&input), nullptr)) && input) input->Release();
    }
    auto module = automatic ? GetModuleHandleW(L"sampe-runtime.asi") : LoadLibraryW(argv[1]);
    CHECK(module);
    auto init = reinterpret_cast<void(*)()>(GetProcAddress(module, "InitializeASI"));
    auto flags = reinterpret_cast<unsigned(*)()>(GetProcAddress(module, "SAMPEEngineFlags"));
    auto stop = reinterpret_cast<BOOL(*)()>(GetProcAddress(module, "ShutdownSAMPE"));
    CHECK(init && flags && stop);
    if (!automatic) init();
    for (int i = 0; i < 100 && !flags(); ++i) {
        Sleep(10);
        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
    }
    CHECK(flags() == 15);
    for (int i = 0; i < 9; ++i) CHECK(std::memcmp(before[i], reinterpret_cast<void*>(sites[i]), 5));
    CHECK(tick(0, 0.5) == 0 && tick(0, 0.5) == 1);
    CHECK(tick(1, 200.5) == 200 && tick(1, 200.5) == 201);
    CHECK(tick(2, 100.5) == 100 && tick(2, 100.5) == 101);
    CHECK(tick(3, 0.75) == 0 && tick(3, 0.25) == 1);
    CHECK(keeps_sse());
    CHECK(invoke(4) == 123456789 && invoke(5) == 71);
    CHECK(invoke(4) != 123456789);
    SendMessageW(window, WM_KILLFOCUS, 0, 0);
    CHECK(invoke(4) == 123456789);
    DIMOUSESTATE2 sample{};
    sample.lX = 25;
    auto mouse = reinterpret_cast<HRESULT(__cdecl*)(DIMOUSESTATE2*)>(sites[6] - 4);
    CHECK(mouse(&sample) == DIERR_NOTACQUIRED && sample.lX == 0);
    CHECK(invoke(7) == 43 && invoke(8) == 43);
    CHECK(stop() && !flags());
    for (int i = 0; i < 9; ++i) CHECK(!std::memcmp(before[i], reinterpret_cast<void*>(sites[i]), 5));
    CHECK(tick(0, 0.5) == 17 && mouse(&sample) == 99);
    CHECK(SetEnvironmentVariableW(L"SAMPE_ENGINE_FIXES", L"frames"));
    init();
    CHECK(flags() == 2 && tick(0, 0.5) == 17);
    auto other = LoadLibraryW(bundled ? L".\\SilentPatchSA.asi" : argv[4]);
    CHECK(other);
    SendMessageW(window, WM_ACTIVATEAPP, FALSE, 0);
    CHECK(!flags() && stop() && FreeLibrary(other));
    init();
    CHECK(flags() == 2);
    CHECK(DestroyWindow(window) && !flags());
    for (int i = 0; i < 9; ++i) CHECK(!std::memcmp(before[i], reinterpret_cast<void*>(sites[i]), 5));
    return 0;
}
