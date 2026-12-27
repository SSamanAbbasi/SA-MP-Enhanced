#pragma once

#include <windows.h>
#include <d3d9.h>
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include <array>
#include <cstdint>
#include <string_view>

namespace sampe::runtime {

enum Feature : unsigned { timers = 1, frames = 2, mouse = 4, graphics = 8 };
constexpr unsigned all_features = timers | frames | mouse | graphics;
unsigned options(std::wstring_view config) noexcept;
unsigned requested_engine() noexcept;
bool attach_engine(HWND window, unsigned features) noexcept;
bool detach_engine() noexcept;
void focus_changed(bool focused) noexcept;
unsigned active_engine() noexcept;

// QPC ticks in the same units as the existing engine limiter.
struct FrameClock {
    std::int64_t start = -1;
    void reset() noexcept { start = -1; }
    DWORD elapsed(std::int64_t now, DWORD original) const noexcept;
};

class MouseReader {
    bool focus_acquire_ = true;
public:
    void on_focus() noexcept { focus_acquire_ = true; }

    template<class Device>
    HRESULT poll(Device* device, DIMOUSESTATE2* out, bool focused) noexcept {
        if (!out) return E_POINTER;
        *out = {};
        if (!device || !focused) return DIERR_NOTACQUIRED;
        DIMOUSESTATE2 sample{};
        const bool allow_acquire = focus_acquire_;
        focus_acquire_ = false;
        HRESULT hr = device->GetDeviceState(sizeof(sample), &sample);
        if (hr == DIERR_INPUTLOST || (allow_acquire && hr == DIERR_NOTACQUIRED)) {
            hr = device->Acquire();
            if (FAILED(hr)) return hr;
            sample = {};
            hr = device->GetDeviceState(sizeof(sample), &sample);
        }
        if (SUCCEEDED(hr)) *out = sample;
        return hr;
    }
};

// Only the native renderer can safely reset its own resources. On NOTRESET
// allow the ordinary BeginUpdate path to release, reset and recreate them.
template<class Device, class Begin>
int begin_camera(Device* device, bool owner_thread, Begin original) noexcept {
    if (device && owner_thread && device->TestCooperativeLevel() == D3DERR_DEVICELOST)
        return 0;
    return original();
}

} // namespace sampe::runtime
