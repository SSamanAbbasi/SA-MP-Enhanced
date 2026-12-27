#include <windows.h>
#include <cstdio>
#include <thread>

namespace {
int commands{}, closes{}, passed{}, lost{};
constexpr LPARAM alt = 1L << 29;
constexpr LPARAM repeat = 1L << 30;
constexpr char game_class[] = "Grand theft auto San Andreas";

// Deliberately swallow system keys as in the original failure case.
LRESULT CALLBACK game(HWND window, UINT msg, WPARAM key, LPARAM info) {
    if (msg == WM_SYSKEYDOWN || msg == WM_SYSKEYUP) { ++passed; return 0; }
    if (msg == WM_SYSCOMMAND && (key & 0xFFF0) == SC_CLOSE) ++commands;
    if (msg == WM_CLOSE) { ++closes; return 0; }
    if (msg == WM_KILLFOCUS) { ++lost; return 0; }
    return DefWindowProcA(window, msg, key, info);
}

void pump() {
    MSG msg{};
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
}

HWND create(const char* cls) {
    return CreateWindowExA(0, cls, "Synthetic host", WS_OVERLAPPEDWINDOW,
        0, 0, 100, 100, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
}

void close_key(HWND window) {
    SendMessageA(window, WM_SYSKEYDOWN, VK_F4, alt | 1);
    SendMessageA(window, WM_SYSKEYDOWN, VK_F4, alt | repeat | 2);
    pump();
}
}

#define CHECK(test) do { if (!(test)) { std::fprintf(stderr, "Line %d failed: %s\n", __LINE__, #test); return 1; } } while (false)

int wmain(int argc, wchar_t** argv) {
    CHECK(argc == 5);
    auto module = LoadLibraryW(argv[1]);
    CHECK(module);
    const auto init = reinterpret_cast<void(*)()>(GetProcAddress(module, "InitializeASI"));
    const auto stop = reinterpret_cast<BOOL(*)()>(GetProcAddress(module, "ShutdownSAMPE"));
    const auto status = reinterpret_cast<unsigned(*)()>(GetProcAddress(module, "SAMPEStatus"));
    CHECK(init && stop && status);
    WNDCLASSA wc{};
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpfnWndProc = game;
    wc.lpszClassName = game_class;
    CHECK(RegisterClassA(&wc));
    wc.lpszClassName = "Other";
    CHECK(RegisterClassA(&wc));
    HWND other = create("Other");
    HWND window = create(game_class);
    CHECK(window && other);
    close_key(window);
    CHECK(!commands && !closes && passed == 2);
    SetEnvironmentVariableW(L"SAMPE_WINDOW_FIXES", nullptr);
    SetEnvironmentVariableW(L"SAMPE_ENGINE_FIXES", nullptr);
    SetEnvironmentVariableW(L"SAMPE_LOCAL_PROFILE", nullptr);
    init();
    CHECK(status() == 0);
    CHECK(SetEnvironmentVariableW(L"SAMPE_WINDOW_FIXES", L"close,capture"));
    init();
    CHECK(status() == 1);
    CHECK(SetEnvironmentVariableW(L"SAMPE_LOCAL_PROFILE", argv[3]));
    init();
    CHECK(status() == 1);
    CHECK(SetEnvironmentVariableW(L"SAMPE_LOCAL_PROFILE", argv[2]));
    const auto flags = reinterpret_cast<unsigned(*)()>(GetProcAddress(module, "SAMPEEngineFlags"));
    CHECK(flags && SetEnvironmentVariableW(L"SAMPE_ENGINE_FIXES", L"timers,frames,mouse,d3d9"));
    init();
    CHECK(status() == 1 && !flags() && stop());
    CHECK(SetEnvironmentVariableW(L"SAMPE_ENGINE_FIXES", nullptr));
    CHECK(SetEnvironmentVariableW(L"SAMPE_WINDOW_FIXES", L"unknown"));
    init();
    CHECK(status() == 0);
    CHECK(SetEnvironmentVariableW(L"SAMPE_WINDOW_FIXES", L"close,capture"));
    init();
    init();
    CHECK(status() == 3);
    BOOL wrong_thread = TRUE;
    std::thread([&] { wrong_thread = stop(); }).join();
    CHECK(!wrong_thread && status() == 3);
    close_key(other);
    CHECK(!commands && !closes);
    SendMessageA(window, WM_SYSKEYDOWN, VK_F4, 1);
    SendMessageA(window, WM_SYSKEYDOWN, VK_RETURN, alt);
    SendMessageA(window, WM_SYSKEYUP, VK_F4, alt);
    CHECK(passed == 7);
    close_key(window);
    CHECK(commands == 1 && closes == 1 && passed == 7);
    SetCapture(other);
    SendMessageA(window, WM_KILLFOCUS, 0, 0);
    CHECK(GetCapture() == other);
    SetCapture(window);
    CHECK(GetCapture() == window);
    SendMessageA(window, WM_KILLFOCUS, 0, 0);
    CHECK(!GetCapture() && lost == 2);
    CHECK(stop() && stop());
    close_key(window);
    CHECK(closes == 1 && passed == 9);
    CHECK(DestroyWindow(window));

    CHECK(SetEnvironmentVariableW(L"SAMPE_WINDOW_FIXES", L"capture"));
    init();
    CHECK(status() == 2 && stop());
    Sleep(130);
    pump();
    CHECK(status() == 0);
    init();
    CHECK(status() == 2);
    window = create(game_class);
    CHECK(window);
    for (int i = 0; i < 200 && status() == 2; ++i) { Sleep(10); pump(); }
    CHECK(status() == 3);
    close_key(window);
    CHECK(closes == 1);
    SetCapture(window);
    SendMessageA(window, WM_ACTIVATE, WA_INACTIVE, 0);
    CHECK(!GetCapture());
    CHECK(DestroyWindow(window) && status() == 0);

    CHECK(SetEnvironmentVariableW(L"SAMPE_WINDOW_FIXES", L"close"));
    window = create(game_class);
    CHECK(window);
    init();
    CHECK(status() == 3);
    SetCapture(window);
    SendMessageA(window, WM_KILLFOCUS, 0, 0);
    CHECK(GetCapture() == window);
    ReleaseCapture();
    HMODULE conflict = LoadLibraryW(argv[4]);
    CHECK(conflict);
    close_key(window);
    CHECK(status() == 4 && closes == 1);
    CHECK(stop());
    init();
    CHECK(status() == 4);
    CHECK(FreeLibrary(conflict));
    CHECK(DestroyWindow(window) && DestroyWindow(other));
    return 0;
}
