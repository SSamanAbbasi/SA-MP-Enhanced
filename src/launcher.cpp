#include "sampe/installation.hpp"
#include "sampe/preflight.hpp"
#include "sampe/settings.hpp"

#include <windows.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <wrl/client.h>

#include <algorithm>
#include <string>

namespace {

using Microsoft::WRL::ComPtr;

constexpr int browse_id = 101;
constexpr int inspect_id = 102;
constexpr int connect_id = 103;
constexpr int recent_id = 104;
constexpr int favorites_id = 105;
constexpr int favorite_id = 106;
constexpr int port_id = 107;
constexpr int save_name_id = 108;

std::wstring control_text(HWND control) {
    const int length = GetWindowTextLengthW(control);
    std::wstring text(static_cast<size_t>(length) + 1, L'\0');
    text.resize(static_cast<size_t>(GetWindowTextW(control, text.data(), length + 1)));
    return text;
}

bool matches_registered_game(const std::filesystem::path& directory) {
    std::wstring installed_path(32768, L'\0');
    DWORD bytes = static_cast<DWORD>(installed_path.size() * sizeof(wchar_t));
    if (RegGetValueW(HKEY_CURRENT_USER, sampe::samp_key, L"gta_sa_exe",
            RRF_RT_REG_SZ, nullptr, installed_path.data(), &bytes) != ERROR_SUCCESS) {
        return false;
    }
    installed_path.resize(std::char_traits<wchar_t>::length(installed_path.c_str()));
    const std::filesystem::path registered(installed_path);
    if (!registered.is_absolute()) {
        return false;
    }
    std::error_code error;
    const auto resolved = std::filesystem::canonical(registered, error);
    if (error) {
        return false;
    }
    const auto expected = std::filesystem::canonical(directory / L"gta_sa.exe", error);
    return !error && CompareStringOrdinal(resolved.c_str(), -1, expected.c_str(), -1, TRUE)
        == CSTR_EQUAL;
}

struct Window {
    HWND parent{};
    HWND directory{};
    HWND results{};
    HWND label{};
    HWND browse{};
    HWND inspect{};
    HWND name_label{};
    HWND player_name{};
    HWND save_name{};
    HWND port_label{};
    HWND port{};
    HWND connect{};
    HWND recent{};
    HWND favorites{};
    HWND favorite{};
    bool interactive{};
    bool connection_started{};
    std::vector<unsigned> favorite_ports;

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
        MoveWindow(name_label, 20, 128, 115, 21, TRUE);
        MoveWindow(player_name, 140, 123, 140, 26, TRUE);
        MoveWindow(save_name, 288, 122, 150, 28, TRUE);
        MoveWindow(port_label, 20, 167, 115, 21, TRUE);
        MoveWindow(port, 140, 162, 77, 26, TRUE);
        MoveWindow(connect, 229, 162, 155, 28, TRUE);
        MoveWindow(recent, 20, 201, 126, 158, TRUE);
        MoveWindow(favorites, 154, 201, 126, 158, TRUE);
        MoveWindow(favorite, 288, 200, 150, 28, TRUE);
        MoveWindow(results, 20, 240, right - 20, area.bottom - 260, TRUE);
    }

    static void populate_ports(HWND combo, PCWSTR label, const std::vector<unsigned>& ports) {
        SendMessageW(combo, CB_RESETCONTENT, 0, 0);
        SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label));
        for (const auto value : ports) {
            const auto text = std::to_wstring(value);
            const auto index = SendMessageW(combo, CB_ADDSTRING, 0,
                reinterpret_cast<LPARAM>(text.c_str()));
            if (index >= 0) {
                SendMessageW(combo, CB_SETITEMDATA, static_cast<WPARAM>(index), value);
            }
        }
        SendMessageW(combo, CB_SETCURSEL, 0, 0);
    }

    void update_favorite_button() const {
        const auto value = sampe::parse_port(control_text(port));
        const bool saved = std::ranges::find(favorite_ports, value) != favorite_ports.end();
        EnableWindow(favorite, value != 0);
        SetWindowTextW(favorite, saved ? L"Remove &favorite" : L"Save &favorite");
    }

    void refresh_ports(const sampe::Settings& settings) {
        favorite_ports = settings.favorites;
        populate_ports(recent, L"Recent ports", settings.recent);
        populate_ports(favorites, L"Favorite ports", settings.favorites);
        update_favorite_button();
    }

    void restore_settings() {
        const auto settings = sampe::load_settings();
        SetWindowTextW(directory, settings.directory.c_str());
        SetWindowTextW(player_name, sampe::load_player_name().c_str());
        if (!settings.recent.empty()) {
            SetWindowTextW(port, std::to_wstring(settings.recent.front()).c_str());
        }
        refresh_ports(settings);
        if (!settings.directory.empty()) {
            audit();
        }
    }

    bool apply_player_name() const {
        const auto text = control_text(player_name);
        if (!text.empty() && text == sampe::load_player_name()) {
            return true;
        }
        switch (sampe::save_player_name(text)) {
        case sampe::PlayerNameResult::saved:
            return true;
        case sampe::PlayerNameResult::invalid:
            SetWindowTextW(results, L"Enter 3 to 20 characters using letters A–Z, digits, or []()$@._=.");
            SetFocus(player_name);
            return false;
        case sampe::PlayerNameResult::write_failed:
            SetWindowTextW(results, L"Could not save your player name to the original SA-MP settings.");
            return false;
        }
        return false;
    }

    void select_port(HWND combo) const {
        const auto selection = SendMessageW(combo, CB_GETCURSEL, 0, 0);
        if (selection > 0) {
            const auto value = SendMessageW(combo, CB_GETITEMDATA, static_cast<WPARAM>(selection), 0);
            if (value > 0) {
                SetWindowTextW(port, std::to_wstring(value).c_str());
            }
        }
        SendMessageW(combo, CB_SETCURSEL, 0, 0);
        update_favorite_button();
    }

    void toggle_favorite() {
        const auto value = sampe::parse_port(control_text(port));
        if (!value) {
            return;
        }
        const bool saved = std::ranges::find(favorite_ports, value) != favorite_ports.end();
        const bool updated = saved ? sampe::forget_favorite(value) :
            sampe::remember_port(sampe::PortList::favorites, value);
        refresh_ports(sampe::load_settings());
        SetWindowTextW(results, updated ?
            (saved ? L"Local server removed from favorites." : L"Local server saved to favorites.") :
            L"Could not save your favorite ports.");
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
            audit(true);
        }
    }

    void audit(bool save = false) const {
        const auto path = control_text(directory);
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
        report.append(sampe::launch_preflight(path).message).append(L"\r\n");
        report.append(L"\r\nRequired for multiplayer: original GTA San Andreas 1.0 US "
            L"and original SA-MP 0.3.7-R5-1.\r\n"
            L"Local test connects to 127.0.0.1 using the existing SA-MP installation.");
        if (save && interactive) {
            const auto resolved = std::filesystem::canonical(path, error);
            if (error || !sampe::save_directory(resolved.wstring())) {
                report.append(L"\r\nCould not save the selected installation folder.");
            }
        }
        SetWindowTextW(results, report.c_str());
    }

    void connect_local() {
        connection_started = false;
        const unsigned server_port = sampe::parse_port(control_text(port));
        if (!server_port) {
            SetWindowTextW(results, L"Enter a local server port from 1 to 65535.");
            return;
        }
        std::error_code error;
        const std::filesystem::path selected(control_text(directory));
        if (selected.empty() || !std::filesystem::is_directory(selected, error)) {
            SetWindowTextW(results, L"Select an existing installation folder.");
            return;
        }
        const auto game = std::filesystem::canonical(selected, error);
        if (error) {
            SetWindowTextW(results, L"Could not resolve the selected installation folder.");
            return;
        }
        const auto files = sampe::inspect_installation(game);
        using sampe::BinaryStatus;
        if ((files[0].status != BinaryStatus::x86_candidate &&
                files[0].status != BinaryStatus::known_modified) ||
            files[1].status != BinaryStatus::x86_candidate ||
            files[2].status != BinaryStatus::x86_candidate) {
            audit();
            return;
        }
        const auto preflight = sampe::launch_preflight(game);
        if (!preflight.allowed) {
            SetWindowTextW(results, preflight.message.c_str());
            return;
        }
        if (!matches_registered_game(game)) {
            SetWindowTextW(results, L"The original SA-MP launcher is configured for a different "
                L"GTA executable. Select its configured folder or correct the path in SA-MP.");
            return;
        }
        if (interactive && !apply_player_name()) {
            return;
        }

        const auto launcher = game / L"samp.exe";
        std::wstring arguments = L"\"" + launcher.wstring() + L"\" 127.0.0.1:" +
            std::to_wstring(server_port);
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION process{};
        if (!CreateProcessW(launcher.c_str(), arguments.data(), nullptr, nullptr, FALSE, 0,
                nullptr, game.c_str(), &startup, &process)) {
            const auto message = L"Could not open the original SA-MP launcher. Windows error " +
                std::to_wstring(GetLastError()) + L".";
            SetWindowTextW(results, message.c_str());
            return;
        }
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        connection_started = true;
        std::wstring report = L"SA-MP started for the local server. Connection status appears in the game.";
        if (interactive) {
            const bool path_saved = sampe::save_directory(game.wstring());
            const bool port_saved = sampe::remember_port(sampe::PortList::recent, server_port);
            refresh_ports(sampe::load_settings());
            if (!path_saved || !port_saved) {
                report.append(L"\r\nCould not save all launcher settings.");
            }
        }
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
        window->name_label = window->control(0, L"STATIC", L"Player name");
        window->player_name = window->control(WS_TABSTOP | ES_AUTOHSCROLL, L"EDIT", L"",
            0, WS_EX_CLIENTEDGE);
        window->save_name = window->control(WS_TABSTOP, L"BUTTON", L"Save &name", save_name_id);
        window->port_label = window->control(0, L"STATIC", L"127.0.0.1 port");
        window->port = window->control(WS_TABSTOP | ES_NUMBER, L"EDIT", L"7777", port_id, WS_EX_CLIENTEDGE);
        window->connect = window->control(WS_TABSTOP, L"BUTTON", L"Connect &locally", connect_id);
        window->recent = window->control(WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, L"COMBOBOX", L"", recent_id);
        window->favorites = window->control(WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, L"COMBOBOX", L"", favorites_id);
        window->favorite = window->control(WS_TABSTOP, L"BUTTON", L"Save &favorite", favorite_id);
        window->results = window->control(WS_TABSTOP | WS_VSCROLL | ES_MULTILINE |
            ES_READONLY | ES_AUTOVSCROLL, L"EDIT",
            L"Choose a folder to check its GTA and SA-MP files.", 0, WS_EX_CLIENTEDGE);
        if (!window->label || !window->directory || !window->browse ||
            !window->inspect || !window->name_label || !window->player_name || !window->save_name ||
            !window->port_label || !window->port || !window->connect ||
            !window->recent || !window->favorites || !window->favorite || !window->results) {
            return -1;
        }
        SendMessageW(window->directory, EM_SETLIMITTEXT, 32767, 0);
        SendMessageW(window->player_name, EM_SETLIMITTEXT, sampe::player_name_limit, 0);
        SendMessageW(window->port, EM_SETLIMITTEXT, 5, 0);
        return 0;
    case WM_GETMINMAXINFO:
        reinterpret_cast<MINMAXINFO*>(lparam)->ptMinTrackSize = {480, 370};
        return 0;
    case WM_SIZE:
        window->layout();
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wparam)) {
        case browse_id: window->choose_directory(); return 0;
        case inspect_id: window->audit(true); return 0;
        case save_name_id:
            if (window->apply_player_name()) {
                SetWindowTextW(window->results, L"Player name saved for SA-MP.");
            }
            return 0;
        case connect_id: window->connect_local(); return 0;
        case port_id:
            if (HIWORD(wparam) == EN_CHANGE && window->favorite) {
                window->update_favorite_button();
            }
            return 0;
        case recent_id:
        case favorites_id:
            if (HIWORD(wparam) == CBN_SELCHANGE) {
                window->select_port(reinterpret_cast<HWND>(lparam));
            }
            return 0;
        case favorite_id: window->toggle_favorite(); return 0;
        }
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, message, wparam, lparam);
}

int run_launcher(HINSTANCE instance, int show, PCWSTR test_directory, PCWSTR test_port) {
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
    window.interactive = !test_directory;
    const auto hwnd = CreateWindowExW(WS_EX_CONTROLPARENT, name,
        L"SA-MP Enhanced · Installation", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, 650, 440, nullptr, nullptr, instance, &window);
    if (!hwnd) {
        return 1;
    }
    if (test_directory) {
        SetWindowTextW(window.directory, test_directory);
        SetWindowTextW(window.port, test_port);
        SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(connect_id, BN_CLICKED),
            reinterpret_cast<LPARAM>(window.connect));
        const bool started = window.connection_started;
        DestroyWindow(hwnd);
        return started ? 0 : 1;
    }
    window.restore_settings();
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
    int argc{};
    const auto argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) {
        return 1;
    }
    const bool test = argc == 4 && std::wstring_view(argv[1]) == L"--connect-local";
    if (argc != 1 && !test) {
        LocalFree(argv);
        return 2;
    }
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    const auto result = run_launcher(instance, show, test ? argv[2] : nullptr,
        test ? argv[3] : nullptr);
    LocalFree(argv);
    if (SUCCEEDED(com)) {
        CoUninitialize();
    }
    return result;
}
