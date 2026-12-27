#include "sampe/installation.hpp"
#include "sampe/preflight.hpp"
#include "sampe/runtime/engine.hpp"

#include <windows.h>
#include <commctrl.h>
#include <atomic>
#include <string_view>

namespace {
enum class Status : unsigned { off, rejected, waiting, active, conflict, failed };
enum Fix : unsigned { close_key = 1, capture = 2 };

std::atomic<Status> status{Status::off};
std::atomic<DWORD> owner{};
HWND attached{};
UINT_PTR discovery{};
ULONGLONG deadline{};
unsigned fixes{};
unsigned engine_fixes{};

unsigned requested() {
    wchar_t value[32]{};
    const DWORD n = GetEnvironmentVariableW(L"SAMPE_WINDOW_FIXES", value, 32);
    if (!n || n >= 32) return 0;
    const std::wstring_view config(value, n);
    if (config == L"close") return close_key;
    if (config == L"capture") return capture;
    if (config == L"close,capture") return close_key | capture;
    return 0;
}

bool trusted_host() {
    std::wstring name(32768, L'\0');
    const DWORD n = GetModuleFileNameW(nullptr, name.data(), static_cast<DWORD>(name.size()));
    if (!n || n >= name.size()) return false;
    name.resize(n);
    const std::filesystem::path exe(name);
    if (_wcsicmp(exe.filename().c_str(), L"gta_sa.exe")) return false;
    const auto game = exe.parent_path();
    if (const auto client = GetModuleHandleW(L"samp.dll")) {
        std::wstring loaded(32768, L'\0');
        const auto count = GetModuleFileNameW(client, loaded.data(), static_cast<DWORD>(loaded.size()));
        if (!count || count >= loaded.size()) return false;
        loaded.resize(count);
        std::error_code error;
        if (!std::filesystem::equivalent(game / L"samp.dll", loaded, error)) return false;
    }
    const auto files = sampe::inspect_installation(game);
    using enum sampe::BinaryStatus;
    return (files[0].status == x86_candidate || files[0].status == known_modified)
        && files[1].status == x86_candidate && files[2].status == x86_candidate
        && sampe::launch_preflight(game, true).allowed;
}

bool conflict() {
    return GetModuleHandleW(L"SilentPatchSA.asi") || GetModuleHandleW(L"GTASA.FusionFix.asi")
        || GetModuleHandleW(L"GTASA.WidescreenFix.asi")
        || (engine_fixes && (GetModuleHandleW(L"FramerateVigilante.asi")
            || GetModuleHandleW(L"FramerateVigilanteSA.asi")));
}

LRESULT CALLBACK window_proc(HWND window, UINT msg, WPARAM key, LPARAM info,
                             UINT_PTR id, DWORD_PTR) {
    if (msg == WM_NCDESTROY) {
        const bool restored = sampe::runtime::detach_engine();
        RemoveWindowSubclass(window, window_proc, id);
        attached = nullptr;
        status = restored ? Status::off : Status::failed;
        owner = 0;
        return DefSubclassProc(window, msg, key, info);
    }
    const bool closing = (fixes & close_key) && msg == WM_SYSKEYDOWN &&
        key == VK_F4 && (info & (1L << 29));
    const bool losing_focus = msg == WM_KILLFOCUS || (msg == WM_ACTIVATEAPP && !key)
        || (msg == WM_ACTIVATE && LOWORD(key) == WA_INACTIVE);
    const bool gaining_focus = msg == WM_SETFOCUS || (msg == WM_ACTIVATEAPP && key)
        || (msg == WM_ACTIVATE && LOWORD(key) != WA_INACTIVE);
    if (closing || losing_focus || gaining_focus) {
        if (conflict()) {
            fixes = 0;
            status = sampe::runtime::detach_engine() ? Status::conflict : Status::failed;
        } else if (closing) {
            // Queue exactly one standard close request. The game still owns shutdown.
            if ((info & (1L << 30)) || PostMessageW(window, WM_SYSCOMMAND, SC_CLOSE, 0))
                return 0;
        } else {
            sampe::runtime::focus_changed(gaining_focus);
            if ((fixes & capture) && losing_focus && GetCapture() == window) ReleaseCapture();
        }
    }
    return DefSubclassProc(window, msg, key, info);
}

void stop_discovery() {
    if (discovery) {
        KillTimer(nullptr, discovery);
        discovery = 0;
    }
}

BOOL CALLBACK try_window(HWND window, LPARAM) {
    wchar_t cls[128]{};
    if (GetWindow(window, GW_OWNER) || (GetWindowLongPtrW(window, GWL_STYLE) & WS_CHILD) ||
        !GetClassNameW(window, cls, 128) || _wcsicmp(cls, L"Grand theft auto San Andreas"))
        return TRUE;
    if (conflict()) status = Status::conflict;
    else if (!SetWindowSubclass(window, window_proc, 1, 0)) status = Status::failed;
    else if (engine_fixes && !sampe::runtime::attach_engine(window, engine_fixes)) {
        RemoveWindowSubclass(window, window_proc, 1);
        status = Status::rejected;
    } else {
        attached = window;
        status = Status::active;
    }
    return FALSE;
}

void CALLBACK discover(HWND, UINT, UINT_PTR token, DWORD) {
    if (owner != GetCurrentThreadId() || token != discovery || !token) return;
    if (GetTickCount64() >= deadline) status = Status::failed;
    else EnumThreadWindows(GetCurrentThreadId(), try_window, 0);
    if (status != Status::waiting) stop_discovery();
}
}

// A loader calls this outside DllMain on the game's UI thread.
extern "C" void InitializeASI() noexcept {
    DWORD empty = 0;
    if (!owner.compare_exchange_strong(empty, GetCurrentThreadId())) return;
    try {
        fixes = requested();
        engine_fixes = sampe::runtime::requested_engine();
        if (!fixes && !engine_fixes) { status = Status::off; owner = 0; return; }
        if (!trusted_host()) { status = Status::rejected; owner = 0; return; }
        if (conflict()) { status = Status::conflict; owner = 0; return; }

        // A dispatched timer can outlive KillTimer. Keep callback code valid until process exit.
        HMODULE module{};
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(&attached), &module)) {
            status = Status::failed;
            owner = 0;
            return;
        }
        status = Status::waiting;
        EnumThreadWindows(GetCurrentThreadId(), try_window, 0);
        if (status == Status::waiting) {
            deadline = GetTickCount64() + 30000;
            discovery = SetTimer(nullptr, 0, 100, discover);
            if (!discovery) status = Status::failed;
        }
    } catch (...) {
        status = Status::failed;
    }
}

extern "C" BOOL ShutdownSAMPE() noexcept {
    const auto thread = owner.load();
    if (!thread) return TRUE;
    if (thread != GetCurrentThreadId()) return FALSE;
    stop_discovery();
    if (!sampe::runtime::detach_engine()) { status = Status::failed; return FALSE; }
    if (attached && !RemoveWindowSubclass(attached, window_proc, 1)) return FALSE;
    attached = nullptr;
    fixes = 0;
    status = Status::off;
    owner = 0;
    return TRUE;
}

extern "C" unsigned SAMPEStatus() noexcept {
    return static_cast<unsigned>(status.load());
}

extern "C" unsigned SAMPEEngineFlags() noexcept {
    return sampe::runtime::active_engine();
}
