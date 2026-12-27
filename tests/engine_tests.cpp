#include "game10.hpp"
#include "sampe/preflight.hpp"
#include "sampe/runtime/timing.hpp"

#include <cstdio>
#include <fstream>
#include <limits>

using namespace sampe::runtime;
using namespace sampe::runtime::sa10;

#define CHECK(test) do { if (!(test)) { std::fprintf(stderr, "Line %d failed: %s\n", __LINE__, #test); return 1; } } while (false)

namespace {
struct FakeMouse {
    HRESULT first{DI_OK}, acquired{DI_OK}, second{DI_OK};
    int reads{}, attempts{};
    HRESULT GetDeviceState(DWORD size, void* data) {
        if (size != sizeof(DIMOUSESTATE2)) return DIERR_INVALIDPARAM;
        static_cast<DIMOUSESTATE2*>(data)->lX = ++reads;
        return reads == 1 ? first : second;
    }
    HRESULT Acquire() { ++attempts; return acquired; }
};

struct FakeDevice {
    HRESULT state{};
    int queries{};
    HRESULT TestCooperativeLevel() { ++queries; return state; }
};

int devices() {
    MouseReader reader;
    DIMOUSESTATE2 out{};
    FakeMouse input;
    CHECK(reader.poll(&input, &out, false) == DIERR_NOTACQUIRED && !input.reads);
    CHECK(reader.poll(&input, &out, true) == DI_OK && out.lX == 1 && !input.attempts);
    input = {DIERR_INPUTLOST, DIERR_INPUTLOST};
    CHECK(reader.poll(&input, &out, true) == DIERR_INPUTLOST && out.lX == 0);
    CHECK(input.reads == 1 && input.attempts == 1);
    input = {DIERR_INPUTLOST};
    CHECK(reader.poll(&input, &out, true) == DI_OK && out.lX == 2 && input.attempts == 1);
    input = {DIERR_NOTACQUIRED};
    CHECK(reader.poll(&input, &out, true) == DIERR_NOTACQUIRED && input.attempts == 0);
    reader.on_focus();
    input = {DIERR_NOTACQUIRED, DIERR_OTHERAPPHASPRIO};
    CHECK(reader.poll(&input, &out, true) == DIERR_OTHERAPPHASPRIO && input.attempts == 1);
    input = {DIERR_NOTACQUIRED};
    CHECK(reader.poll(&input, &out, true) == DIERR_NOTACQUIRED && !input.attempts);
    input = {DIERR_INPUTLOST, DI_OK, DIERR_INPUTLOST};
    CHECK(reader.poll(&input, &out, true) == DIERR_INPUTLOST && input.reads == 2 && !out.lX);
    input = {DIERR_INVALIDPARAM};
    CHECK(reader.poll(&input, &out, true) == DIERR_INVALIDPARAM && !input.attempts);

    FakeDevice d3d;
    int begins{};
    auto begin = [&] { ++begins; return 42; };
    for (HRESULT state : {D3D_OK, D3DERR_DEVICELOST, D3DERR_DEVICELOST,
            D3DERR_DEVICENOTRESET, D3D_OK, D3DERR_DRIVERINTERNALERROR}) {
        d3d.state = state;
        CHECK(begin_camera(&d3d, true, begin) == (state == D3DERR_DEVICELOST ? 0 : 42));
    }
    CHECK(begins == 4 && d3d.queries == 6);
    CHECK(begin_camera(&d3d, false, begin) == 42 && d3d.queries == 6);
    CHECK(begin_camera<FakeDevice>(nullptr, true, begin) == 42);
    return 0;
}

int real_device() {
    HWND window = CreateWindowW(L"STATIC", L"Device test", WS_OVERLAPPEDWINDOW,
        0, 0, 128, 128, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    CHECK(window);
    auto* api = Direct3DCreate9(D3D_SDK_VERSION);
    CHECK(api);
    D3DPRESENT_PARAMETERS params{};
    params.Windowed = TRUE;
    params.SwapEffect = D3DSWAPEFFECT_DISCARD;
    params.hDeviceWindow = window;
    params.BackBufferWidth = params.BackBufferHeight = 32;
    IDirect3DDevice9* d3d{};
    auto hr = api->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window,
        D3DCREATE_SOFTWARE_VERTEXPROCESSING, &params, &d3d);
    if (FAILED(hr)) {
        std::fprintf(stderr, "D3D9 HAL unavailable: %08lx\n", static_cast<unsigned long>(hr));
        api->Release();
        DestroyWindow(window);
        return 2;
    }
    auto begin = [&] { return SUCCEEDED(d3d->BeginScene()) && SUCCEEDED(d3d->EndScene()) ? 1 : 0; };
    CHECK(begin_camera(d3d, true, begin) == 1);
    params.BackBufferWidth = 64;
    CHECK(SUCCEEDED(d3d->Reset(&params)));
    CHECK(begin_camera(d3d, true, begin) == 1);
    d3d->Release();
    api->Release();
    DestroyWindow(window);
    std::puts("D3D9 HAL: begin/end before and after owner reset passed");
    return 0;
}

int inspect(const std::filesystem::path& game) {
    CHECK(sampe::launch_preflight(game, true).allowed);
    // Inspect the authenticated PE as bytes only. No library or game load.
    std::ifstream file(game / L"gta_sa.exe", std::ios::binary);
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS32 nt{};
    IMAGE_SECTION_HEADER code{};
    CHECK(file.read(reinterpret_cast<char*>(&dos), sizeof(dos)) && dos.e_magic == IMAGE_DOS_SIGNATURE);
    CHECK(file.seekg(dos.e_lfanew) && file.read(reinterpret_cast<char*>(&nt), sizeof(nt)));
    CHECK(nt.Signature == IMAGE_NT_SIGNATURE && nt.OptionalHeader.ImageBase == base &&
        nt.FileHeader.Machine == IMAGE_FILE_MACHINE_I386 &&
        nt.FileHeader.SizeOfOptionalHeader == sizeof(IMAGE_OPTIONAL_HEADER32));
    CHECK(file.read(reinterpret_cast<char*>(&code), sizeof(code)) &&
        (code.Characteristics & IMAGE_SCN_MEM_EXECUTE));
    Plan observed{};
    for (size_t i = 0; i < sites.size(); ++i) {
        const auto offset = sites[i].call - base - code.VirtualAddress;
        CHECK(offset < code.SizeOfRawData && code.SizeOfRawData - offset >= sizeof(Call));
        CHECK(file.seekg(static_cast<std::streamoff>(code.PointerToRawData) + offset) &&
            file.read(reinterpret_cast<char*>(observed[i].data()), sizeof(Call)));
    }
    CHECK(matches(observed, all_features));
    std::printf("Verified %zu original call destinations on disk\n", sites.size());
    return 0;
}
}

int wmain(int argc, wchar_t** argv) {
    if (argc == 2 && std::wstring_view(argv[1]) == L"--d3d9") return real_device();
    if (argc == 3 && std::wstring_view(argv[1]) == L"--inspect") return inspect(argv[2]);
    CHECK(argc == 1);
    CHECK(options(L"timers,frames,mouse,d3d9") == all_features);
    CHECK(options(L"mouse,frames") == (mouse | frames));
    for (auto bad : {L"", L"timer", L"frames,", L",frames", L"mouse,mouse", L"d3d9,other"})
        CHECK(!options(bad));
    Plan plan{};
    for (size_t i = 0; i < sites.size(); ++i) plan[i] = original_call(sites[i]);
    CHECK(matches(plan, all_features));
    for (size_t i = 0; i < sites.size(); ++i) {
        for (auto& byte : plan[i]) {
            byte ^= 1;
            CHECK(!matches(plan, all_features));
            CHECK(matches(plan, all_features & ~sites[i].feature));
            byte ^= 1;
        }
    }
    FrameClock clock;
    CHECK(clock.elapsed(750, 3) == 3);
    clock.start = 500;
    CHECK(clock.elapsed(499, 3) == 3 && clock.elapsed(750, 3) == 250);
    CHECK(clock.elapsed(1LL << 40, 3) == MAXDWORD);
    clock.reset();
    CHECK(clock.elapsed(751, 4) == 4);
    TimerDeltas t;
    CHECK(t.total(Timer::non_clipped, 2500000000.75) == 2500000000u);
    CHECK(t.total(Timer::non_clipped, 2500000000.25) == 2500000001u);
    CHECK(t.total(Timer::pause_mode, 4294967295.75) == MAXDWORD);
    CHECK(t.total(Timer::pause_mode, 4294967295.25) == 0u);
    CHECK(t.total(Timer::non_clipped, 99.75) == 99u);
    CHECK(t.total(Timer::non_clipped, 0.25) == 0u);
    CHECK(!t.total(Timer::game, 1) && !t.total(Timer::pause_mode, -1.0));
    CHECK(!t.total(Timer::pause_mode, std::numeric_limits<double>::quiet_NaN()));
    return devices();
}
