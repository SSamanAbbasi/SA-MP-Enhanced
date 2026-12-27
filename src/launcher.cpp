#include "sampe/installation.hpp"

#include <windows.h>
#include <shobjidl.h>
#include <wrl/client.h>

#include <string>

namespace {

using Microsoft::WRL::ComPtr;

constexpr int browse_id = 101;
constexpr int inspect_id = 102;

struct Window {
    HWND parent{};
    HWND directory{};
    HWND results{};
    HWND label{};
    HWND browse{};
    HWND inspect{};

    HWND control(DWORD style, PCWSTR type, PCWSTR text, int id = 0, DWORD extended = 0) const {
        const auto child = CreateWindowExW(extended, type, text, WS_CHILD | WS_VISIBLE | style,
            0, 0, 0, 0, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
            GetModuleHandleW(nullptr), nullptr);
        SendMessageW(child, WM_SETFONT,
            reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
        return child;
    }

    void layout() const {
        RECT area{};
        GetClientRect(parent, &area);
        const int right = area.right - 20;
        MoveWindow(label, 20, 20, right - 20, 20, TRUE);
        MoveWindow(directory, 20, 44, right - 124, 26, TRUE);
        MoveWindow(browse, right - 94, 44, 94, 26, TRUE);
        MoveWindow(inspect, 20, 82, 132, 28, TRUE);
        MoveWindow(results, 20, 124, right - 20, area.bottom - 144, TRUE);
    }

    void choose_directory() const {
        ComPtr<IFileOpenDialog> dialog;
        if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                IID_PPV_ARGS(dialog.GetAddressOf()))) ||
            FAILED(dialog->SetOptions(FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST))) {
            MessageBoxW(parent, L"Enter the installation folder in the path field.",
                L"Folder picker unavailable", MB_OK | MB_ICONINFORMATION);
            return;
        }
        if (FAILED(dialog->Show(parent))) {
            return;
        }
        ComPtr<IShellItem> item;
        PWSTR path{};
        if (SUCCEEDED(dialog->GetResult(item.GetAddressOf())) &&
            SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
            SetWindowTextW(directory, path);
            CoTaskMemFree(path);
            audit();
        }
    }

    void audit() const {
        const int length = GetWindowTextLengthW(directory);
        std::wstring path(static_cast<size_t>(length) + 1, L'\0');
        path.resize(static_cast<size_t>(GetWindowTextW(directory, path.data(), length + 1)));
        std::error_code error;
        if (path.empty() || !std::filesystem::is_directory(path, error)) {
            SetWindowTextW(results, L"Select an existing installation folder.");
            return;
        }

        std::wstring report;
        for (const auto& file : sampe::inspect_installation(path)) {
            report.append(file.name).append(L"    ").append(sampe::status_text(file.status))
                .append(L"\r\n");
        }
        report.append(L"\r\nRequired for multiplayer: original GTA San Andreas 1.0 US "
            L"and original SA-MP 0.3.7-R5-1.\r\n"
            L"Multiplayer launch is unavailable in this development build.");
        SetWindowTextW(results, report.c_str());
    }
};

LRESULT CALLBACK window_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    auto* window = reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (message) {
    case WM_NCCREATE: {
        window = static_cast<Window*>(reinterpret_cast<CREATESTRUCTW*>(lparam)->lpCreateParams);
        window->parent = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(window));
        return TRUE;
    }
    case WM_CREATE:
        window->label = window->control(0, L"STATIC", L"GTA San Andreas installation folder");
        window->directory = window->control(WS_TABSTOP | ES_AUTOHSCROLL, L"EDIT", L"",
            0, WS_EX_CLIENTEDGE);
        window->browse = window->control(WS_TABSTOP, L"BUTTON", L"&Browse…", browse_id);
        window->inspect = window->control(WS_TABSTOP, L"BUTTON", L"&Check installation", inspect_id);
        window->results = window->control(WS_TABSTOP | WS_VSCROLL | ES_MULTILINE |
            ES_READONLY | ES_AUTOVSCROLL, L"EDIT",
            L"Choose a folder to check its GTA and SA-MP files.", 0, WS_EX_CLIENTEDGE);
        if (!window->label || !window->directory || !window->browse ||
            !window->inspect || !window->results) {
            return -1;
        }
        SendMessageW(window->directory, EM_SETLIMITTEXT, 32767, 0);
        return 0;
    case WM_GETMINMAXINFO:
        reinterpret_cast<MINMAXINFO*>(lparam)->ptMinTrackSize = {480, 315};
        return 0;
    case WM_SIZE:
        window->layout();
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wparam)) {
        case browse_id: window->choose_directory(); return 0;
        case inspect_id: window->audit(); return 0;
        }
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, message, wparam, lparam);
}

int run_launcher(HINSTANCE instance, int show) {
    const wchar_t name[] = L"SampeInstallation";
    WNDCLASSW cls{};
    cls.lpfnWndProc = window_proc;
    cls.hInstance = instance;
    cls.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    cls.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    cls.lpszClassName = name;
    if (!RegisterClassW(&cls)) {
        return 1;
    }

    Window window;
    const auto hwnd = CreateWindowExW(WS_EX_CONTROLPARENT, name,
        L"SA-MP Enhanced · Installation", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, 650, 400, nullptr, nullptr, instance, &window);
    if (!hwnd) {
        return 1;
    }
    ShowWindow(hwnd, show);
    SetFocus(window.directory);

    MSG message{};
    BOOL result{};
    while ((result = GetMessageW(&message, nullptr, 0, 0)) > 0) {
        if (!IsDialogMessageW(hwnd, &message)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    return result < 0 ? 1 : static_cast<int>(message.wParam);
}
} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    const auto result = run_launcher(instance, show);
    if (SUCCEEDED(com)) {
        CoUninitialize();
    }
    return result;
}
