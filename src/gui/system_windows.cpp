// @component gui
// @purpose   Adapter SystemPort pro Windows: jedno skryte okno pro ikonu v oblasti oznameni a jeji menu (Shell_NotifyIcon), notifikace jako bublina (NIF_INFO, Windows 10+ ji ukaze jako toast), zamceni relace (WTS_SESSION_LOCK) a necinnost (GetLastInputInfo).
// @depends   log
// @thread    gui
//
// Zpravy skryteho okna rozesila smycka udalosti SDL (PeekMessage/DispatchMessage pro vsechna okna
// vlakna GUI), proto port vznika i zanika na vlakne GUI a fronta udalosti nepotrebuje zamek.
// Bublina potrebuje ikonu: kdyz aplikace ikonu nema, port ji na dobu bubliny prida a pak odebere.
#if defined(_WIN32)

#include "system_ports.h"

#include <ithaca/log/log.h>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#include <wtsapi32.h>

#include <string>
#include <vector>

namespace ithaca::gui {
namespace {

constexpr UINT kIconId = 1;
constexpr UINT kCallbackMessage = WM_APP + 1;
constexpr wchar_t kWindowClass[] = L"IthacaGuiSystemPort";

std::wstring toWide(const std::string& text) {
    if (text.empty()) return {};
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    if (length <= 0) return {};                      // neplatne UTF-8 = prazdny text
    std::wstring out(static_cast<size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), length);
    return out;
}

// Zkopiruje text do pole pevne delky NOTIFYICONDATAW (oriznuti, vzdy ukonceno nulou).
template <size_t N>
void copyField(wchar_t (&field)[N], const std::wstring& text) {
    const size_t count = text.size() < N - 1 ? text.size() : N - 1;
    for (size_t i = 0; i < count; ++i) field[i] = text[i];
    field[count] = L'\0';
}

// RGBA8 -> HICON (32bitova DIB s alfou a prazdna maska).
HICON makeIcon(const io::Image& icon) {
    BITMAPV5HEADER header{};
    header.bV5Size = sizeof(header);
    header.bV5Width = icon.width;
    header.bV5Height = -icon.height;                 // shora dolu
    header.bV5Planes = 1;
    header.bV5BitCount = 32;
    header.bV5Compression = BI_BITFIELDS;
    header.bV5RedMask = 0x00FF0000;
    header.bV5GreenMask = 0x0000FF00;
    header.bV5BlueMask = 0x000000FF;
    header.bV5AlphaMask = 0xFF000000;
    void* bits = nullptr;
    HDC dc = GetDC(nullptr);
    HBITMAP color = CreateDIBSection(dc, reinterpret_cast<BITMAPINFO*>(&header), DIB_RGB_COLORS, &bits, nullptr, 0);
    ReleaseDC(nullptr, dc);
    if (color == nullptr || bits == nullptr) return nullptr;
    auto* out = static_cast<uint8_t*>(bits);
    for (int y = 0; y < icon.height; ++y) {
        const uint8_t* row = icon.pixels.data() + static_cast<size_t>(y) * static_cast<size_t>(icon.stride);
        for (int x = 0; x < icon.width; ++x) {
            uint8_t* px = out + (static_cast<size_t>(y) * static_cast<size_t>(icon.width) + static_cast<size_t>(x)) * 4;
            px[0] = row[x * 4 + 2];                  // BGRA
            px[1] = row[x * 4 + 1];
            px[2] = row[x * 4 + 0];
            px[3] = row[x * 4 + 3];
        }
    }
    HBITMAP mask = CreateBitmap(icon.width, icon.height, 1, 1, nullptr);
    ICONINFO info{};
    info.fIcon = TRUE;
    info.hbmColor = color;
    info.hbmMask = mask;
    HICON handle = mask != nullptr ? CreateIconIndirect(&info) : nullptr;
    DeleteObject(color);
    if (mask != nullptr) DeleteObject(mask);
    return handle;
}

class WindowsSystemPort final : public SystemPort {
public:
    WindowsSystemPort() {
        instance_ = GetModuleHandleW(nullptr);
        WNDCLASSEXW window_class{};
        window_class.cbSize = sizeof(window_class);
        window_class.lpfnWndProc = &WindowsSystemPort::windowProc;
        window_class.hInstance = instance_;
        window_class.lpszClassName = kWindowClass;
        // Trida uz muze byt registrovana (druhy AppHost v procesu): to neni chyba.
        if (RegisterClassExW(&window_class) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
            LOG_WARN("gui", "system port: RegisterClassEx failed (%lu)", GetLastError());
            return;
        }
        // Obycejne skryte okno, ne HWND_MESSAGE: WM_WTSSESSION_CHANGE a TaskbarCreated chodi jen
        // oknum nejvyssi urovne.
        window_ = CreateWindowExW(0, kWindowClass, L"", WS_OVERLAPPED, 0, 0, 0, 0, nullptr, nullptr, instance_, this);
        if (window_ == nullptr) {
            LOG_WARN("gui", "system port: CreateWindowEx failed (%lu)", GetLastError());
            return;
        }
        taskbar_created_ = RegisterWindowMessageW(L"TaskbarCreated");
        session_registered_ = WTSRegisterSessionNotification(window_, NOTIFY_FOR_THIS_SESSION) != FALSE;
        if (!session_registered_) LOG_WARN("gui", "system port: session lock notifications unavailable (%lu)", GetLastError());
    }

    ~WindowsSystemPort() override {
        removeIcon();
        if (icon_ != nullptr) DestroyIcon(icon_);
        if (window_ != nullptr) {
            if (session_registered_) WTSUnRegisterSessionNotification(window_);
            SetWindowLongPtrW(window_, GWLP_USERDATA, 0);
            DestroyWindow(window_);
        }
    }

    Status showTray(const TrayIcon& tray) override {
        if (window_ == nullptr) return makeError(ErrorCode::Device, "tray icon: no message window");
        HICON icon = makeIcon(tray.icon);
        if (icon == nullptr) return makeError(ErrorCode::Device, "tray icon: cannot create icon");
        if (icon_ != nullptr) DestroyIcon(icon_);
        icon_ = icon;
        tooltip_ = toWide(tray.tooltip);
        menu_ = tray.menu;
        tray_wanted_ = true;
        return addOrUpdateIcon();
    }

    void hideTray() override {
        tray_wanted_ = false;
        menu_.clear();
        if (!balloon_active_) removeIcon();          // bublina si ikonu jeste drzi
    }

    Status showNotification(const SystemNotification& notification) override {
        if (window_ == nullptr) return makeError(ErrorCode::Device, "notification: no message window");
        if (!icon_added_) {
            const Status added = addOrUpdateIcon();
            if (!added.ok()) return added;
        }
        NOTIFYICONDATAW data = baseData();
        data.uFlags = NIF_INFO;
        copyField(data.szInfoTitle, toWide(notification.title));
        copyField(data.szInfo, toWide(notification.body));
        data.dwInfoFlags = NIIF_USER | NIIF_LARGE_ICON;
        if (Shell_NotifyIconW(NIM_MODIFY, &data) == FALSE) return makeError(ErrorCode::Device, "notification: Shell_NotifyIcon refused");
        balloon_active_ = true;
        balloon_id_ = notification.id;               // Windows ukaze jen jednu bublinu najednou
        return okStatus();
    }

    std::optional<uint64_t> userIdleMilliseconds() const override {
        LASTINPUTINFO info{};
        info.cbSize = sizeof(info);
        if (GetLastInputInfo(&info) == FALSE) return std::nullopt;
        return static_cast<uint64_t>(static_cast<DWORD>(GetTickCount() - info.dwTime));   // pretoceni po 49 dnech
    }

    // Bez registrace WTS zamceni nehlasime; jinak se pri startu predpoklada odemcena relace.
    std::optional<bool> sessionLocked() const override {
        if (!session_registered_) return std::nullopt;
        return locked_;
    }

    void takeEvents(std::vector<SystemEvent>& out) override {
        out.insert(out.end(), events_.begin(), events_.end());
        events_.clear();
    }

private:
    NOTIFYICONDATAW baseData() const {
        NOTIFYICONDATAW data{};
        data.cbSize = sizeof(data);
        data.hWnd = window_;
        data.uID = kIconId;
        return data;
    }

    Status addOrUpdateIcon() {
        NOTIFYICONDATAW data = baseData();
        data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
        data.uCallbackMessage = kCallbackMessage;
        data.hIcon = icon_ != nullptr ? icon_ : LoadIconW(nullptr, MAKEINTRESOURCEW(32512));   // IDI_APPLICATION (bez UNICODE je makro char*)
        copyField(data.szTip, tooltip_);
        if (icon_added_) {
            if (Shell_NotifyIconW(NIM_MODIFY, &data) == FALSE) return makeError(ErrorCode::Device, "tray icon: NIM_MODIFY refused");
            return okStatus();
        }
        if (Shell_NotifyIconW(NIM_ADD, &data) == FALSE) return makeError(ErrorCode::Device, "tray icon: NIM_ADD refused");
        icon_added_ = true;
        data.uVersion = NOTIFYICON_VERSION_4;
        if (Shell_NotifyIconW(NIM_SETVERSION, &data) == FALSE) LOG_WARN("gui", "tray icon: NOTIFYICON_VERSION_4 not accepted");
        return okStatus();
    }

    void removeIcon() {
        if (!icon_added_) return;
        NOTIFYICONDATAW data = baseData();
        Shell_NotifyIconW(NIM_DELETE, &data);
        icon_added_ = false;
    }

    void balloonGone() {
        balloon_active_ = false;
        if (!tray_wanted_) removeIcon();
    }

    // Menu ikony: modalni smycka TrackPopupMenu, vybrany prikaz = index polozky + 1.
    void showMenu() {
        if (menu_.empty()) return;
        HMENU menu = CreatePopupMenu();
        if (menu == nullptr) {
            LOG_WARN("gui", "tray icon: CreatePopupMenu failed (%lu)", GetLastError());
            return;
        }
        for (size_t i = 0; i < menu_.size(); ++i) {
            const TrayMenuItem& item = menu_[i];
            if (item.separator) {
                AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
                continue;
            }
            UINT flags = MF_STRING;
            if (!item.enabled) flags |= MF_GRAYED;
            if (item.checked) flags |= MF_CHECKED;
            AppendMenuW(menu, flags, static_cast<UINT_PTR>(i + 1), toWide(item.label).c_str());
        }
        POINT cursor{};
        GetCursorPos(&cursor);
        SetForegroundWindow(window_);                // jinak menu nezmizi po kliknuti mimo
        const UINT command = static_cast<UINT>(TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, cursor.x,
                                                              cursor.y, 0, window_, nullptr));
        PostMessageW(window_, WM_NULL, 0, 0);
        DestroyMenu(menu);
        if (command >= 1 && command <= menu_.size()) events_.push_back({SystemEventKind::TrayItemSelected, menu_[command - 1].id});
    }

    LRESULT handle(UINT message, WPARAM wparam, LPARAM lparam) {
        if (message == kCallbackMessage) {
            switch (LOWORD(lparam)) {                // NOTIFYICON_VERSION_4: udalost v LOWORD
                case WM_CONTEXTMENU:
                case NIN_SELECT:
                case NIN_KEYSELECT:
                    showMenu();
                    break;
                case NIN_BALLOONUSERCLICK:
                    events_.push_back({SystemEventKind::NotificationClicked, balloon_id_});
                    balloonGone();
                    break;
                case NIN_BALLOONTIMEOUT:
                case NIN_BALLOONHIDE:
                    balloonGone();
                    break;
                default:
                    break;
            }
            return 0;
        }
        if (message == WM_WTSSESSION_CHANGE) {
            if (wparam == WTS_SESSION_LOCK) {
                locked_ = true;
                events_.push_back({SystemEventKind::SessionLocked, {}});
            } else if (wparam == WTS_SESSION_UNLOCK) {
                locked_ = false;
                events_.push_back({SystemEventKind::SessionUnlocked, {}});
            }
            return 0;
        }
        if (taskbar_created_ != 0 && message == taskbar_created_) {
            // Pruzkumnik se restartoval a ikony zapomnel: pridat znovu.
            icon_added_ = false;
            if (tray_wanted_) {
                const Status status = addOrUpdateIcon();
                if (!status.ok()) LOG_WARN("gui", "tray icon not restored after taskbar restart: %s", errorText(status).c_str());
            }
            return 0;
        }
        return DefWindowProcW(window_, message, wparam, lparam);
    }

    static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
        if (message == WM_NCCREATE) {
            const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lparam);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
        }
        auto* port = reinterpret_cast<WindowsSystemPort*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (port == nullptr || port->window_ != hwnd) return DefWindowProcW(hwnd, message, wparam, lparam);
        return port->handle(message, wparam, lparam);
    }

    HINSTANCE instance_ = nullptr;
    HWND window_ = nullptr;
    UINT taskbar_created_ = 0;
    bool session_registered_ = false;
    bool locked_ = false;
    HICON icon_ = nullptr;
    std::wstring tooltip_;
    std::vector<TrayMenuItem> menu_;
    bool tray_wanted_ = false;
    bool icon_added_ = false;
    bool balloon_active_ = false;
    std::string balloon_id_;
    std::vector<SystemEvent> events_;
};

}  // namespace

std::unique_ptr<SystemPort> makeNativeSystemPort() { return std::make_unique<WindowsSystemPort>(); }

}  // namespace ithaca::gui

#endif  // _WIN32
