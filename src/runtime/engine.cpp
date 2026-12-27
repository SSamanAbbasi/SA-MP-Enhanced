#include "game10.hpp"
#include "sampe/runtime/timing.hpp"

#include <atomic>
#include <cmath>
#include <cstring>
#include <limits>

namespace sampe::runtime {
using namespace sa10;
namespace {
TimerDeltas clocks;
FrameClock frame;
MouseReader reader;
DWORD game_thread{};
HWND game_window{};
std::atomic<unsigned> enabled{};
unsigned installed{};

bool on_thread() noexcept { return GetCurrentThreadId() == game_thread; }

DWORD __cdecl frame_elapsed() noexcept {
    const auto original = reinterpret_cast<DWORD(__cdecl*)()>(sites[4].original);
    LARGE_INTEGER now{};
    if (!(enabled & frames) || !on_thread() || frame.start < 0 ||
        !QueryPerformanceCounter(&now) || now.QuadPart < frame.start) return original();
    return frame.elapsed(now.QuadPart, 0);
}

int __cdecl idle(int event, void* data) noexcept {
    if ((enabled & frames) && on_thread()) {
        LARGE_INTEGER now{};
        frame.start = QueryPerformanceCounter(&now) ? now.QuadPart : -1;
    }
    const auto original = reinterpret_cast<int(__cdecl*)(int, void*)>(sites[5].original);
    return original(event, data);
}

HRESULT __cdecl sample_mouse(DIMOUSESTATE2* out) noexcept {
    if (!(enabled & mouse) || !on_thread())
        return reinterpret_cast<HRESULT(__cdecl*)(DIMOUSESTATE2*)>(sites[6].original)(out);
    const auto ps = *reinterpret_cast<const std::byte* const*>(platform);
    auto* input = ps ? *reinterpret_cast<IDirectInputDevice8A* const*>(ps + mouse_offset) : nullptr;
    return reader.poll(input, out, GetForegroundWindow() == game_window);
}

int __cdecl camera(void* view) noexcept {
    const auto original = reinterpret_cast<int(__cdecl*)(void*)>(sites[7].original);
    if (!(enabled & graphics) || !on_thread()) return original(view);
    auto* d3d = *reinterpret_cast<IDirect3DDevice9* const*>(device);
    return begin_camera(d3d, true, [=] { return original(view); });
}

const std::array<std::uintptr_t, sites.size()> adapters{
    reinterpret_cast<std::uintptr_t>(&game_delta),
    reinterpret_cast<std::uintptr_t>(&non_clipped_total),
    reinterpret_cast<std::uintptr_t>(&pause_total),
    reinterpret_cast<std::uintptr_t>(&script_delta),
    reinterpret_cast<std::uintptr_t>(&frame_elapsed),
    reinterpret_cast<std::uintptr_t>(&idle),
    reinterpret_cast<std::uintptr_t>(&sample_mouse),
    reinterpret_cast<std::uintptr_t>(&camera),
    reinterpret_cast<std::uintptr_t>(&camera)
};

Call instruction(const Site& site, std::uintptr_t destination) noexcept {
    static_assert(sizeof(std::uintptr_t) == 4);
    Call result{0xE8};
    const auto displacement = destination - site.call - result.size();
    std::memcpy(result.data() + 1, &displacement, sizeof(displacement));
    return result;
}

bool image_page(std::uintptr_t address, std::size_t length, bool code) noexcept {
    MEMORY_BASIC_INFORMATION page{};
    if (!VirtualQuery(reinterpret_cast<void*>(address), &page, sizeof(page)) ||
        reinterpret_cast<std::uintptr_t>(page.AllocationBase) != base ||
        page.State != MEM_COMMIT || page.Type != MEM_IMAGE ||
        (page.Protect & (PAGE_GUARD | PAGE_NOACCESS)) ||
        address - reinterpret_cast<std::uintptr_t>(page.BaseAddress) + length > page.RegionSize)
        return false;
    return !code || (page.Protect & (PAGE_EXECUTE_READ | PAGE_EXECUTE_WRITECOPY | PAGE_EXECUTE_READWRITE));
}

bool ready(unsigned features) noexcept {
    if (reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)) != base) return false;
    if ((features & mouse) && !image_page(platform, sizeof(void*), false)) return false;
    if ((features & graphics) && !image_page(device, sizeof(void*), false)) return false;
    Plan observed{};
    for (std::size_t i = 0; i < sites.size(); ++i) {
        const auto& site = sites[i];
        if (!(site.feature & features)) continue;
        if (!image_page(site.call, sizeof(Call), true) || !image_page(site.original, 1, true))
            return false;
        std::memcpy(observed[i].data(), reinterpret_cast<void*>(site.call), sizeof(Call));
    }
    return matches(observed, features);
}

// Only the fixed sites above in the current game image are eligible. The
// window thread owns the game loop and installs/restores outside its callbacks.
bool change_site(std::size_t i, bool undo) noexcept {
    const auto& site = sites[i];
    const auto original = original_call(site);
    const auto replacement = instruction(site, adapters[i]);
    auto* address = reinterpret_cast<void*>(site.call);
    const auto& expected = undo ? replacement : original;
    const auto& desired = undo ? original : replacement;
    if (std::memcmp(address, expected.data(), expected.size()) != 0) return false;
    DWORD protection{};
    if (!VirtualProtect(address, sizeof(Call), PAGE_EXECUTE_WRITECOPY, &protection)) return false;
    std::memcpy(address, desired.data(), desired.size());
    if (undo) installed &= ~(1u << i);
    else installed |= 1u << i;
    DWORD unused{};
    const auto restored = VirtualProtect(address, sizeof(Call), protection, &unused);
    return FlushInstructionCache(GetCurrentProcess(), address, sizeof(Call)) && restored;
}
} // namespace

namespace sa10 {
Call original_call(const Site& site) noexcept { return instruction(site, site.original); }

bool matches(const Plan& plan, unsigned features) noexcept {
    if (!features || (features & ~all_features)) return false;
    for (std::size_t i = 0; i < sites.size(); ++i) {
        if ((sites[i].feature & features) && plan[i] != original_call(sites[i])) return false;
    }
    return true;
}

void reset_clocks() noexcept {
    clocks.reset();
    frame.reset();
}

// GTA's conversion helper consumes ST(0) and returns EDX:EAX. Other x87
// stack entries are live at the non-clipped site.
static std::int64_t __cdecl convert(Timer channel, double input) noexcept {
    if ((enabled & timers) && on_thread()) {
        if (channel == Timer::non_clipped || channel == Timer::pause_mode) {
            if (auto total = clocks.total(channel, input)) return *total;
        } else if (auto step = clocks.advance(channel, input)) {
            return *step;
        }
    }
    if (!std::isfinite(input) || input < -0x1p63 || input >= 0x1p63)
        return std::numeric_limits<std::int64_t>::min();
    return static_cast<std::int64_t>(input);
}

static_assert(static_cast<unsigned>(Timer::game) == 0 &&
              static_cast<unsigned>(Timer::non_clipped) == 1 &&
              static_cast<unsigned>(Timer::pause_mode) == 2 &&
              static_cast<unsigned>(Timer::script) == 3);

// The original x87 helper does not consume live SSE values. C++ helpers
// may clobber them, so save the state after popping just the input. FXSAVE
// needs a 16-byte aligned 512-byte area, guaranteed here even for old callers.
__declspec(naked) static void clock_entry() {
    __asm {
        push ebp
        mov ebp, esp
        push ecx
        sub esp, 512
        and esp, -16
        sub esp, 8
        fstp qword ptr [esp]
        fxsave [esp+8]
        fninit
        push dword ptr [ebp+4]
        call convert
        add esp, 12
        fxrstor [esp]
        mov ecx, dword ptr [ebp-4]
        mov esp, ebp
        pop ebp
        add esp, 4
        ret
    }
}

#define GAME_CLOCK_ENTRY(name, channel) \
    __declspec(naked) void name() { \
        __asm push channel \
        __asm jmp clock_entry \
    }
GAME_CLOCK_ENTRY(game_delta, 0)
GAME_CLOCK_ENTRY(non_clipped_total, 1)
GAME_CLOCK_ENTRY(pause_total, 2)
GAME_CLOCK_ENTRY(script_delta, 3)
#undef GAME_CLOCK_ENTRY
} // namespace sa10

unsigned options(std::wstring_view config) noexcept {
    unsigned mask{};
    while (!config.empty()) {
        const auto comma = config.find(L',');
        const auto part = config.substr(0, comma);
        const unsigned bit = part == L"timers" ? timers : part == L"frames" ? frames :
            part == L"mouse" ? mouse : part == L"d3d9" ? graphics : 0u;
        if (!bit || (mask & bit)) return 0;
        mask |= bit;
        if (comma == config.npos) return mask;
        config.remove_prefix(comma + 1);
    }
    return 0;
}

unsigned requested_engine() noexcept {
    wchar_t text[64]{};
    const auto length = GetEnvironmentVariableW(L"SAMPE_ENGINE_FIXES", text, 64);
    return length < 64 ? options({text, length}) : 0;
}

DWORD FrameClock::elapsed(std::int64_t now, DWORD original) const noexcept {
    if (start < 0 || now < start) return original;
    const auto delta = now - start;
    return delta > MAXDWORD ? MAXDWORD : static_cast<DWORD>(delta);
}

void focus_changed(bool focused) noexcept {
    frame.reset();
    if (focused) reader.on_focus();
}

unsigned active_engine() noexcept { return enabled.load(); }

bool attach_engine(HWND window, unsigned features) noexcept {
    if (!features || installed || GetWindowThreadProcessId(window, nullptr) != GetCurrentThreadId() ||
        !ready(features)) return false;
    game_thread = GetCurrentThreadId();
    game_window = window;
    reset_clocks();
    reader.on_focus();
    for (std::size_t i = 0; i < sites.size(); ++i) {
        if ((features & sites[i].feature) && !change_site(i, false)) {
            detach_engine();
            return false;
        }
    }
    enabled = features;
    return true;
}

bool detach_engine() noexcept {
    if (installed && !on_thread()) return false;
    enabled = 0;
    bool ok = true;
    for (std::size_t i = sites.size(); i-- > 0;) {
        if ((installed & (1u << i)) && !change_site(i, true)) ok = false;
    }
    reset_clocks();
    return ok;
}
} // namespace sampe::runtime
