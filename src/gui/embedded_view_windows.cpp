// @component gui
// @purpose   Windows implementace EmbeddedView nad dcerinym HWND a Direct3D 11 (hardware s automatickym WARP fallbackem), izolovanym kontextem ImGui, Win32 schrankou a asynchronnimi dialogy IFileDialog.
// @depends   core, log, util, io, view, render_api
// @thread    gui
//
// Hostitel pro vlozene rozhrani (DAW pluginy VST3 i jine rodicovske HWND na Windows). Bezi bez
// SDL a OpenGL, vyhradne nad Win32 a Direct3D 11. Kazda instance ma vlastni ImGuiContext*,
// GuiContextState, D3D11Renderer, ImageStore, UiShared a ImGuiUi; pri kazdem vstupu z OS (WndProc)
// i z verejnych metod EmbeddedView aktivuje ScopedGuiContext.
#if defined(_WIN32)

#include <ithaca/gui/embedded_view.h>

#include "d3d11_renderer.h"
#include "dialog_results.h"
#include "fonts.h"
#include "gui_context.h"
#include "imgui_ui.h"
#include "input_map.h"
#include "theme_internal.h"

#include <ithaca/core/result.h>
#include <ithaca/gui/texts.h>
#include <ithaca/gui/theme.h>
#include <ithaca/io/image.h>
#include <ithaca/io/native_vfs.h>
#include <ithaca/log/log.h>
#include <ithaca/render/renderer.h>
#include <ithaca/util/config_dir.h>
#include <ithaca/util/utf8_path.h>
#include <ithaca/view/app.h>
#include <ithaca/view/dialogs.h>
#include <ithaca/view/input.h>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <windowsx.h>
#include <d3d11.h>
#include <dxgi.h>
#include <objbase.h>
#include <shellapi.h>
#include <shobjidl.h>

#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>
#include <imgui_internal.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <iterator>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#ifndef WM_DPICHANGED_AFTERPARENT
#define WM_DPICHANGED_AFTERPARENT 0x02E3
#endif

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam,
                                                             LPARAM lParam);

namespace ithaca::gui {

namespace {

using Clock = std::chrono::steady_clock;

constexpr wchar_t kEmbeddedWindowClass[] = L"IthacaEmbeddedD3D11View";
constexpr UINT_PTR kRenderTimerId = 1;

float millisecondsSince(Clock::time_point start) {
    return std::chrono::duration<float, std::milli>(Clock::now() - start).count();
}

// Lehky vlastni RAII chytry ukazatel nad IUnknown::AddRef() / Release() (bez ATL).
template <typename T>
class ComPtr {
public:
    ComPtr() noexcept = default;
    explicit ComPtr(T* ptr) noexcept : ptr_(ptr) {}
    ~ComPtr() noexcept { reset(); }

    ComPtr(const ComPtr& other) noexcept : ptr_(other.ptr_) {
        if (ptr_ != nullptr) ptr_->AddRef();
    }
    ComPtr& operator=(const ComPtr& other) noexcept {
        if (this != &other) {
            if (other.ptr_ != nullptr) other.ptr_->AddRef();
            reset();
            ptr_ = other.ptr_;
        }
        return *this;
    }
    ComPtr(ComPtr&& other) noexcept : ptr_(other.ptr_) { other.ptr_ = nullptr; }
    ComPtr& operator=(ComPtr&& other) noexcept {
        if (this != &other) {
            reset();
            ptr_ = other.ptr_;
            other.ptr_ = nullptr;
        }
        return *this;
    }

    void reset(T* ptr = nullptr) noexcept {
        if (ptr_ != nullptr) ptr_->Release();
        ptr_ = ptr;
    }

    T* get() const noexcept { return ptr_; }
    T* operator->() const noexcept { return ptr_; }
    explicit operator bool() const noexcept { return ptr_ != nullptr; }

    T** put() noexcept {
        reset();
        return &ptr_;
    }

private:
    T* ptr_ = nullptr;
};

// Prevod UTF-8 <-> UTF-16 pro Win32 API.
std::wstring utf8ToWide(const std::string& utf8) {
    if (utf8.empty()) return {};
    const int len = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()),
                                        nullptr, 0);
    if (len <= 0) return {};
    std::wstring out(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), len);
    return out;
}

std::string wideToUtf8(const wchar_t* wide, int wide_len = -1) {
    if (wide == nullptr) return {};
    if (wide_len == 0) return {};
    const int len = WideCharToMultiByte(CP_UTF8, 0, wide, wide_len, nullptr, 0, nullptr, nullptr);
    if (len <= 0) return {};
    std::string out(static_cast<size_t>(len), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide, wide_len, out.data(), len, nullptr, nullptr);
    if (wide_len < 0 && !out.empty() && out.back() == '\0') out.pop_back();
    return out;
}

// HINSTANCE aktualniho modulu (EXE i plugin DLL).
HINSTANCE currentModuleInstance() {
    HMODULE module = nullptr;
    if (GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&currentModuleInstance), &module) != FALSE &&
        module != nullptr) {
        return module;
    }
    return GetModuleHandleW(nullptr);
}

// Jednorazova vlaknove bezpecna registrace tridy dcerineho okna.
bool ensureWindowClassRegistered(HINSTANCE instance, WNDPROC wnd_proc) {
    static std::once_flag once;
    static bool registered = false;
    std::call_once(once, [&]() {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_DBLCLKS;
        wc.lpfnWndProc = wnd_proc;
        wc.hInstance = instance;
        wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));  // IDC_ARROW
        wc.lpszClassName = kEmbeddedWindowClass;
        if (RegisterClassExW(&wc) != 0 || GetLastError() == ERROR_CLASS_ALREADY_EXISTS) {
            registered = true;
        }
    });
    return registered;
}

// Dynamicke nacteni GetDpiForWindow z user32.dll (fallback 96 DPI -> 1.0f).
float queryWindowPixelScale(HWND hwnd) {
    using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
    static const GetDpiForWindowFn fn = []() -> GetDpiForWindowFn {
        HMODULE user32 = GetModuleHandleW(L"user32.dll");
        if (user32 == nullptr) return nullptr;
        FARPROC proc = GetProcAddress(user32, "GetDpiForWindow");
        GetDpiForWindowFn out = nullptr;
        static_assert(sizeof(out) == sizeof(proc));
        if (proc != nullptr) std::memcpy(&out, &proc, sizeof(out));
        return out;
    }();
    if (fn != nullptr && hwnd != nullptr) {
        const UINT dpi = fn(hwnd);
        if (dpi > 0) return static_cast<float>(dpi) / 96.0f;
    }
    return 1.0f;
}

// Oznaci aktualni obsah schranky Windows proti historii a monitorovani.
void markWin32ClipboardSensitive(HWND owner) {
    if (OpenClipboard(owner) == FALSE && OpenClipboard(nullptr) == FALSE) return;
    const UINT exclude_fmt = RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing");
    const UINT history_fmt = RegisterClipboardFormatW(L"CanIncludeInClipboardHistory");
    if (exclude_fmt != 0) {
        HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, sizeof(DWORD));
        if (mem != nullptr && SetClipboardData(exclude_fmt, mem) == nullptr) GlobalFree(mem);
    }
    if (history_fmt != 0) {
        HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, sizeof(DWORD));
        if (mem != nullptr && SetClipboardData(history_fmt, mem) == nullptr) GlobalFree(mem);
    }
    CloseClipboard();
}

// Prevede vzor filtru kontraktu ("wav;wave") na Win32 wildcard ("*.wav;*.wave").
std::wstring buildFilterPattern(const std::string& pattern) {
    std::string out;
    size_t pos = 0;
    while (pos <= pattern.size()) {
        size_t semi = pattern.find(';', pos);
        if (semi == std::string::npos) semi = pattern.size();
        size_t start = pos;
        size_t end = semi;
        while (start < end && (pattern[start] == ' ' || pattern[start] == '\t')) ++start;
        while (end > start && (pattern[end - 1] == ' ' || pattern[end - 1] == '\t')) --end;
        if (end > start) {
            const std::string token = pattern.substr(start, end - start);
            if (!out.empty()) out += ';';
            if (token == "*" || token == "*.*") {
                out += "*.*";
            } else if (token.size() >= 2 && token[0] == '*' && token[1] == '.') {
                out += token;
            } else if (token[0] == '.') {
                out += '*';
                out += token;
            } else {
                out += "*.";
                out += token;
            }
        }
        pos = semi + 1;
    }
    if (out.empty()) out = "*.*";
    return utf8ToWide(out);
}

// Prvni konkretni pripona filtru pro vychozi priponu ukladani (bez tecky a hvezdicky).
std::wstring firstExtensionFromFilters(const std::vector<view::FileFilter>& filters) {
    for (const view::FileFilter& filter : filters) {
        size_t pos = 0;
        while (pos <= filter.pattern.size()) {
            size_t semi = filter.pattern.find(';', pos);
            if (semi == std::string::npos) semi = filter.pattern.size();
            size_t start = pos;
            size_t end = semi;
            while (start < end && (filter.pattern[start] == ' ' || filter.pattern[start] == '\t')) ++start;
            while (end > start && (filter.pattern[end - 1] == ' ' || filter.pattern[end - 1] == '\t')) --end;
            if (end > start) {
                std::string token = filter.pattern.substr(start, end - start);
                if (token.size() >= 2 && token[0] == '*' && token[1] == '.') token = token.substr(2);
                else if (!token.empty() && token[0] == '.') token = token.substr(1);
                if (!token.empty() && token.find('*') == std::string::npos &&
                    token.find('?') == std::string::npos) {
                    return utf8ToWide(token);
                }
            }
            pos = semi + 1;
        }
    }
    return {};
}

std::wstring normalizeBackslashes(std::wstring path) {
    for (wchar_t& ch : path) {
        if (ch == L'/') ch = L'\\';
    }
    return path;
}

// Asynchronni systemove dialogy Windows (IFileOpenDialog / IFileSaveDialog) na pomocnem vlakne STA.
class Win32Dialogs final : public view::Dialogs {
public:
    void setOwner(HWND owner) noexcept { owner_ = owner; }

    view::DialogId openFile(const std::vector<view::FileFilter>& filters,
                            const std::string& start_dir, bool many) override {
        return launch(Mode::OpenFile, filters, start_dir, many);
    }

    view::DialogId openFolder(const std::string& start_dir) override {
        return launch(Mode::OpenFolder, {}, start_dir, false);
    }

    view::DialogId saveFile(const std::vector<view::FileFilter>& filters,
                            const std::string& start_path) override {
        return launch(Mode::SaveFile, filters, start_path, false);
    }

    bool take(view::DialogId id, std::vector<std::string>& paths) override {
        return results_->take(id, paths);
    }

private:
    enum class Mode { OpenFile, OpenFolder, SaveFile };

    struct ComInitGuard {
        bool initialized = false;
        ComInitGuard() {
            const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
            initialized = SUCCEEDED(hr);
        }
        ~ComInitGuard() {
            if (initialized) CoUninitialize();
        }
        ComInitGuard(const ComInitGuard&) = delete;
        ComInitGuard& operator=(const ComInitGuard&) = delete;
    };

    static void setDialogFolder(IFileDialog* dialog, const std::wstring& dir) {
        if (dialog == nullptr || dir.empty()) return;
        IShellItem* raw_folder = nullptr;
        const std::wstring norm = normalizeBackslashes(dir);
        if (SUCCEEDED(SHCreateItemFromParsingName(norm.c_str(), nullptr, IID_PPV_ARGS(&raw_folder))) &&
            raw_folder != nullptr) {
            ComPtr<IShellItem> folder(raw_folder);
            dialog->SetFolder(folder.get());
        }
    }

    static void runWorker(std::shared_ptr<DialogResults> results, view::DialogId id, HWND owner,
                          Mode mode, std::vector<view::FileFilter> filters, std::string start,
                          bool many) {
        std::vector<std::string> picked;
        {
            ComInitGuard com;
            if (com.initialized) {
                std::vector<std::wstring> names;
                std::vector<std::wstring> specs_text;
                std::vector<COMDLG_FILTERSPEC> specs;
                names.reserve(filters.size());
                specs_text.reserve(filters.size());
                specs.reserve(filters.size());
                for (const view::FileFilter& filter : filters) {
                    names.push_back(utf8ToWide(filter.name.empty() ? filter.pattern : filter.name));
                    specs_text.push_back(buildFilterPattern(filter.pattern));
                    specs.push_back(COMDLG_FILTERSPEC{names.back().c_str(), specs_text.back().c_str()});
                }

                HWND valid_owner = (owner != nullptr && IsWindow(owner)) ? owner : nullptr;

                if (mode == Mode::SaveFile) {
                    IFileSaveDialog* raw_dlg = nullptr;
                    if (SUCCEEDED(CoCreateInstance(__uuidof(FileSaveDialog), nullptr,
                                                   CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&raw_dlg))) &&
                        raw_dlg != nullptr) {
                        ComPtr<IFileSaveDialog> dlg(raw_dlg);
                        DWORD opts = 0;
                        if (SUCCEEDED(dlg->GetOptions(&opts))) {
                            dlg->SetOptions(opts | FOS_FORCEFILESYSTEM | FOS_OVERWRITEPROMPT |
                                            FOS_NOCHANGEDIR);
                        }
                        if (!specs.empty()) {
                            dlg->SetFileTypes(static_cast<UINT>(specs.size()), specs.data());
                            dlg->SetFileTypeIndex(1);
                        }
                        const std::wstring def_ext = firstExtensionFromFilters(filters);
                        if (!def_ext.empty()) dlg->SetDefaultExtension(def_ext.c_str());

                        if (!start.empty()) {
                            std::error_code ec;
                            const std::filesystem::path start_path = util::u8path(start);
                            if (std::filesystem::is_directory(start_path, ec)) {
                                setDialogFolder(dlg.get(), utf8ToWide(start));
                            } else {
                                if (start_path.has_parent_path()) {
                                    setDialogFolder(dlg.get(),
                                                    utf8ToWide(util::u8str(start_path.parent_path())));
                                }
                                if (start_path.has_filename()) {
                                    const std::wstring fname =
                                        utf8ToWide(util::u8str(start_path.filename()));
                                    if (!fname.empty()) dlg->SetFileName(fname.c_str());
                                }
                            }
                        }

                        if (SUCCEEDED(dlg->Show(valid_owner))) {
                            ComPtr<IShellItem> item;
                            if (SUCCEEDED(dlg->GetResult(item.put())) && item) {
                                PWSTR raw = nullptr;
                                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &raw)) &&
                                    raw != nullptr) {
                                    picked.push_back(wideToUtf8(raw));
                                    CoTaskMemFree(raw);
                                }
                            }
                        }
                    }
                } else {
                    IFileOpenDialog* raw_dlg = nullptr;
                    if (SUCCEEDED(CoCreateInstance(__uuidof(FileOpenDialog), nullptr,
                                                   CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&raw_dlg))) &&
                        raw_dlg != nullptr) {
                        ComPtr<IFileOpenDialog> dlg(raw_dlg);
                        DWORD opts = 0;
                        if (SUCCEEDED(dlg->GetOptions(&opts))) {
                            opts |= FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR;
                            if (mode == Mode::OpenFolder) opts |= FOS_PICKFOLDERS;
                            else if (many) opts |= FOS_ALLOWMULTISELECT;
                            dlg->SetOptions(opts);
                        }
                        if (mode == Mode::OpenFile && !specs.empty()) {
                            dlg->SetFileTypes(static_cast<UINT>(specs.size()), specs.data());
                            dlg->SetFileTypeIndex(1);
                        }
                        if (!start.empty()) setDialogFolder(dlg.get(), utf8ToWide(start));

                        if (SUCCEEDED(dlg->Show(valid_owner))) {
                            if (mode == Mode::OpenFile && many) {
                                ComPtr<IShellItemArray> items;
                                if (SUCCEEDED(dlg->GetResults(items.put())) && items) {
                                    DWORD count = 0;
                                    if (SUCCEEDED(items->GetCount(&count))) {
                                        for (DWORD i = 0; i < count; ++i) {
                                            ComPtr<IShellItem> item;
                                            if (SUCCEEDED(items->GetItemAt(i, item.put())) && item) {
                                                PWSTR raw = nullptr;
                                                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,
                                                                                   &raw)) &&
                                                    raw != nullptr) {
                                                    picked.push_back(wideToUtf8(raw));
                                                    CoTaskMemFree(raw);
                                                }
                                            }
                                        }
                                    }
                                }
                            } else {
                                ComPtr<IShellItem> item;
                                if (SUCCEEDED(dlg->GetResult(item.put())) && item) {
                                    PWSTR raw = nullptr;
                                    if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &raw)) &&
                                        raw != nullptr) {
                                        picked.push_back(wideToUtf8(raw));
                                        CoTaskMemFree(raw);
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        results->complete(id, std::move(picked));
    }

    view::DialogId launch(Mode mode, const std::vector<view::FileFilter>& filters,
                          const std::string& start, bool many) {
        const view::DialogId id = results_->begin();
        std::shared_ptr<DialogResults> res = results_;
        HWND owner = owner_;
        std::thread(runWorker, std::move(res), id, owner, mode, filters, start, many).detach();
        return id;
    }

    HWND owner_ = nullptr;
    std::shared_ptr<DialogResults> results_ = std::make_shared<DialogResults>();
};

// Vykresli ImDrawData do ciloveho povrchu o fyzickych rozmerech `phys_w x phys_h`.
// ImGui_ImplDX11_RenderDrawData nepouziva FramebufferScale (bere DisplaySize a ClipRect primo),
// proto pri pixel_scale != 1.0 docasne prepocte souradnice do fyzickych pixelu a po vykresleni je
// vrati zpet (zachova idempotenci pro opakovane captureFrame()).
void renderDrawDataScaled(ImDrawData* dd, int phys_w, int phys_h) {
    if (dd == nullptr || dd->DisplaySize.x <= 0.f || dd->DisplaySize.y <= 0.f || phys_w <= 0 ||
        phys_h <= 0) {
        return;
    }
    const float sx = static_cast<float>(phys_w) / dd->DisplaySize.x;
    const float sy = static_cast<float>(phys_h) / dd->DisplaySize.y;
    if (std::fabs(sx - 1.f) < 1e-4f && std::fabs(sy - 1.f) < 1e-4f) {
        ImGui_ImplDX11_RenderDrawData(dd);
        return;
    }

    const ImVec2 orig_pos = dd->DisplayPos;
    const ImVec2 orig_size = dd->DisplaySize;
    std::vector<ImVec2> orig_vtx;
    std::vector<ImVec4> orig_clip;
    orig_vtx.reserve(static_cast<size_t>(std::max(0, dd->TotalVtxCount)));
    size_t total_cmds = 0;
    for (int n = 0; n < dd->CmdListsCount; ++n) {
        total_cmds += static_cast<size_t>(dd->CmdLists[n]->CmdBuffer.Size);
    }
    orig_clip.reserve(total_cmds);

    dd->DisplayPos = ImVec2(orig_pos.x * sx, orig_pos.y * sy);
    dd->DisplaySize = ImVec2(static_cast<float>(phys_w), static_cast<float>(phys_h));
    for (int n = 0; n < dd->CmdListsCount; ++n) {
        ImDrawList* list = dd->CmdLists[n];
        for (int i = 0; i < list->VtxBuffer.Size; ++i) {
            orig_vtx.push_back(list->VtxBuffer[i].pos);
            list->VtxBuffer[i].pos.x *= sx;
            list->VtxBuffer[i].pos.y *= sy;
        }
        for (int i = 0; i < list->CmdBuffer.Size; ++i) {
            orig_clip.push_back(list->CmdBuffer[i].ClipRect);
            ImVec4& clip = list->CmdBuffer[i].ClipRect;
            clip.x *= sx;
            clip.y *= sy;
            clip.z *= sx;
            clip.w *= sy;
        }
    }

    ImGui_ImplDX11_RenderDrawData(dd);

    dd->DisplayPos = orig_pos;
    dd->DisplaySize = orig_size;
    size_t vtx_idx = 0;
    size_t cmd_idx = 0;
    for (int n = 0; n < dd->CmdListsCount; ++n) {
        ImDrawList* list = dd->CmdLists[n];
        for (int i = 0; i < list->VtxBuffer.Size; ++i) {
            list->VtxBuffer[i].pos = orig_vtx[vtx_idx++];
        }
        for (int i = 0; i < list->CmdBuffer.Size; ++i) {
            list->CmdBuffer[i].ClipRect = orig_clip[cmd_idx++];
        }
    }
}

}  // namespace

struct EmbeddedView::Impl final : AppServices {
    EmbeddedViewSpec spec;
    HWND             hwnd = nullptr;
    bool             attached = false;
    bool             detached = false;
    bool             paused = false;
    bool             quit = false;
    bool             using_warp = false;
    bool             win32_backend_ready = false;
    bool             dx11_backend_ready = false;
    bool             has_draw_data = false;
    bool             in_frame = false;
    bool             fonts_dirty = false;
    bool             forwarding_key = false;
    bool             timer_active = false;
    UINT             timer_interval_ms = 0;

    int   logical_width = 0;
    int   logical_height = 0;
    int   phys_width = 0;
    int   phys_height = 0;
    float pixel_scale = 1.f;

    // D3D11 objekty: zarizeni a kontext deklarovany pred RTV / swapchainem (znici se posledni).
    ComPtr<ID3D11Device>           device;
    ComPtr<ID3D11DeviceContext>    context;
    ComPtr<IDXGISwapChain>         swap_chain;
    ComPtr<ID3D11RenderTargetView> main_rtv;

    ImGuiContext*                      imgui_ctx = nullptr;
    GuiContextState                    gui_state;
    std::unique_ptr<render::IRenderer> renderer_owned;
    std::unique_ptr<ImageStore>        image_store;
    UiShared                           shared;
    std::unique_ptr<ImGuiUi>           ui;
    std::unique_ptr<view::IApp>        app;
    Win32Dialogs                       win_dialogs;

    std::vector<std::function<void()>>    deferred;
    std::vector<std::vector<std::string>> drops_ready;
    std::string                           screenshot_path;
    view::FrameInfo                       frame_info;
    render::RendererStats                 final_stats;
    FramePacing                           pacing;

    bool              sensitive_clipboard_pending = false;
    std::string       sensitive_clipboard_value;
    Clock::time_point sensitive_clipboard_deadline{};

    SystemEventHandler       system_handler;
    std::vector<SystemEvent> system_events;
    SystemState              system_state;

    // ---- AppServices ----------------------------------------------------------------------------
    void setTitle(const std::string& title) override { (void)title; }

    void requestQuit() override { quit = true; }

    Status openUrl(const std::string& url) override {
        if (url.empty()) return makeError(ErrorCode::InvalidArgument, "openUrl: empty url");
        const std::wstring wide = utf8ToWide(url);
        const HINSTANCE res = ShellExecuteW(hwnd, L"open", wide.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        if (reinterpret_cast<INT_PTR>(res) <= 32) {
            return makeError(ErrorCode::Device, "openUrl: ShellExecuteW failed");
        }
        return okStatus();
    }

    Status revealInFileManager(const std::string& path) override {
        std::error_code ec;
        const std::filesystem::path target = util::u8path(path);
        if (path.empty() || !std::filesystem::exists(target, ec)) {
            return makeError(ErrorCode::NotFound, "revealInFileManager: path does not exist");
        }
        const std::filesystem::path abs_path = std::filesystem::absolute(target, ec);
        const std::wstring wide_abs = normalizeBackslashes(utf8ToWide(util::u8str(abs_path)));
        HINSTANCE res = nullptr;
        if (std::filesystem::is_directory(abs_path, ec)) {
            res = ShellExecuteW(hwnd, L"open", wide_abs.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        } else {
            const std::wstring params = L"/select,\"" + wide_abs + L"\"";
            res = ShellExecuteW(hwnd, L"open", L"explorer.exe", params.c_str(), nullptr, SW_SHOWNORMAL);
        }
        if (reinterpret_cast<INT_PTR>(res) <= 32) {
            return makeError(ErrorCode::Device, "revealInFileManager: ShellExecuteW failed");
        }
        return okStatus();
    }

    void setClipboardText(const std::string& text) override {
        const std::wstring wide = utf8ToWide(text);
        if (OpenClipboard(hwnd) != FALSE || OpenClipboard(nullptr) != FALSE) {
            if (EmptyClipboard() != FALSE) {
                const size_t bytes = (wide.size() + 1u) * sizeof(wchar_t);
                HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, bytes);
                if (mem != nullptr) {
                    void* dst = GlobalLock(mem);
                    if (dst != nullptr) {
                        std::memcpy(dst, wide.c_str(), bytes);
                        GlobalUnlock(mem);
                        if (SetClipboardData(CF_UNICODETEXT, mem) == nullptr) GlobalFree(mem);
                    } else {
                        GlobalFree(mem);
                    }
                }
            }
            CloseClipboard();
        }
        if (sensitive_clipboard_pending && text != sensitive_clipboard_value) {
            sensitive_clipboard_pending = false;
            sensitive_clipboard_value.clear();
        }
    }

    std::string clipboardText() const override {
        if (OpenClipboard(hwnd) == FALSE && OpenClipboard(nullptr) == FALSE) return {};
        std::string out;
        HANDLE data = GetClipboardData(CF_UNICODETEXT);
        if (data != nullptr) {
            const auto* wide = static_cast<const wchar_t*>(GlobalLock(data));
            if (wide != nullptr) {
                out = wideToUtf8(wide);
                GlobalUnlock(data);
            }
        }
        CloseClipboard();
        return out;
    }

    void setSensitiveClipboardText(const std::string& text, uint32_t clear_after_ms) override {
        setClipboardText(text);
        if (text.empty()) {
            sensitive_clipboard_pending = false;
            sensitive_clipboard_value.clear();
            return;
        }
        markWin32ClipboardSensitive(hwnd);
        sensitive_clipboard_pending = true;
        sensitive_clipboard_value = text;
        sensitive_clipboard_deadline = Clock::now() + std::chrono::milliseconds(clear_after_ms);
    }

    view::Dialogs& dialogs() override { return win_dialogs; }
    Images& images() override { return *image_store; }

    void defer(std::function<void()> fn) override {
        if (fn) deferred.push_back(std::move(fn));
    }

    void requestScreenshot(const std::string& path) override { screenshot_path = path; }

    void setFramePacing(const FramePacing& new_pacing) override { pacing = new_pacing; }

    void setWindowSize(int width, int height) override {
        if (width <= 0 || height <= 0) return;
        width = std::max(width, spec.min_width);
        height = std::max(height, spec.min_height);
        if (spec.on_resize_request) spec.on_resize_request(width, height);
        if (imgui_ctx != nullptr) {
            ScopedGuiContext guard(imgui_ctx, gui_state);
            applySize(width, height);
        } else {
            applySize(width, height);
        }
    }

    view::Vec windowSize() const override {
        return {static_cast<float>(logical_width), static_cast<float>(logical_height)};
    }

    float pixelScale() const override { return pixel_scale; }
    render::IRenderer& renderer() override { return *renderer_owned; }

    void setSystemEventHandler(SystemEventHandler handler) override {
        system_handler = std::move(handler);
    }
    SystemState systemState() const override { return system_state; }

    std::optional<uint64_t> userIdleMilliseconds() const override {
        LASTINPUTINFO info{};
        info.cbSize = sizeof(info);
        if (GetLastInputInfo(&info) == FALSE) return std::nullopt;
        return static_cast<uint64_t>(static_cast<DWORD>(GetTickCount() - info.dwTime));
    }

    void setWindowVisible(bool visible) override {
        if (hwnd != nullptr && IsWindow(hwnd)) {
            ShowWindow(hwnd, visible ? SW_SHOW : SW_HIDE);
        }
        system_state.window_visible = visible;
        if (visible) system_state.window_minimized = false;
    }

    // ---- D3D11 a okno ---------------------------------------------------------------------------
    Status createMainRtv() {
        main_rtv.reset();
        ID3D11Texture2D* raw_back_buffer = nullptr;
        const HRESULT hr = swap_chain->GetBuffer(0, IID_PPV_ARGS(&raw_back_buffer));
        if (FAILED(hr) || raw_back_buffer == nullptr) {
            return makeError(ErrorCode::Device, "IDXGISwapChain::GetBuffer failed");
        }
        ComPtr<ID3D11Texture2D> back_buffer(raw_back_buffer);
        if (FAILED(device->CreateRenderTargetView(back_buffer.get(), nullptr, main_rtv.put()))) {
            return makeError(ErrorCode::Device, "ID3D11Device::CreateRenderTargetView failed");
        }
        return okStatus();
    }

    Status initD3D11() {
        DXGI_SWAP_CHAIN_DESC sd{};
        sd.BufferCount = 2;
        sd.BufferDesc.Width = static_cast<UINT>(phys_width);
        sd.BufferDesc.Height = static_cast<UINT>(phys_height);
        sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        sd.BufferDesc.RefreshRate.Numerator = 60;
        sd.BufferDesc.RefreshRate.Denominator = 1;
        sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
        sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sd.OutputWindow = hwnd;
        sd.SampleDesc.Count = 1;
        sd.SampleDesc.Quality = 0;
        sd.Windowed = TRUE;
        sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

        const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
        D3D_FEATURE_LEVEL obtained_level = D3D_FEATURE_LEVEL_11_0;

        HRESULT hr = D3D11CreateDeviceAndSwapChain(
            nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels,
            static_cast<UINT>(std::size(levels)), D3D11_SDK_VERSION, &sd, swap_chain.put(),
            device.put(), &obtained_level, context.put());

        using_warp = false;
        if (FAILED(hr)) {
            LOG_WARN("gui",
                     "EmbeddedView D3D11 hardware device failed (hr=0x%08lx), falling back to WARP",
                     static_cast<unsigned long>(hr));
            hr = D3D11CreateDeviceAndSwapChain(
                nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, levels,
                static_cast<UINT>(std::size(levels)), D3D11_SDK_VERSION, &sd, swap_chain.put(),
                device.put(), &obtained_level, context.put());
            using_warp = SUCCEEDED(hr);
        }
        if (FAILED(hr) || !device || !context || !swap_chain) {
            return makeError(ErrorCode::Device,
                             "D3D11CreateDeviceAndSwapChain failed (hardware and WARP)");
        }

        // Zakazat DXGI Alt+Enter prevzeti cele obrazovky (v DAW by rozbilo hostitele).
        IDXGIFactory* raw_factory = nullptr;
        if (SUCCEEDED(swap_chain->GetParent(IID_PPV_ARGS(&raw_factory))) && raw_factory != nullptr) {
            ComPtr<IDXGIFactory> factory(raw_factory);
            factory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
        }

        return createMainRtv();
    }

    void resizeSwapChain(int new_phys_w, int new_phys_h) {
        new_phys_w = std::max(1, new_phys_w);
        new_phys_h = std::max(1, new_phys_h);
        if (new_phys_w == phys_width && new_phys_h == phys_height && main_rtv) return;
        phys_width = new_phys_w;
        phys_height = new_phys_h;
        if (!swap_chain || !context) return;

        ID3D11RenderTargetView* null_rtv = nullptr;
        context->OMSetRenderTargets(1, &null_rtv, nullptr);
        main_rtv.reset();
        const HRESULT hr = swap_chain->ResizeBuffers(0, static_cast<UINT>(phys_width),
                                                     static_cast<UINT>(phys_height),
                                                     DXGI_FORMAT_UNKNOWN, 0);
        if (FAILED(hr)) {
            LOG_WARN("gui", "EmbeddedView ResizeBuffers(%dx%d) failed (hr=0x%08lx)", phys_width,
                     phys_height, static_cast<unsigned long>(hr));
            return;
        }
        const Status rtv = createMainRtv();
        if (!rtv.ok()) LOG_WARN("gui", "EmbeddedView recreate RTV failed: %s", errorText(rtv).c_str());
    }

    void applySize(int width, int height) {
        logical_width = std::max(1, width);
        logical_height = std::max(1, height);
        const int target_phys_w =
            std::max(1, static_cast<int>(std::lround(static_cast<float>(logical_width) * pixel_scale)));
        const int target_phys_h =
            std::max(1, static_cast<int>(std::lround(static_cast<float>(logical_height) * pixel_scale)));
        if (hwnd != nullptr && IsWindow(hwnd)) {
            SetWindowPos(hwnd, nullptr, 0, 0, target_phys_w, target_phys_h,
                         SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        resizeSwapChain(target_phys_w, target_phys_h);
        if (imgui_ctx != nullptr && ImGui::GetCurrentContext() == imgui_ctx) {
            ImGui::GetIO().DisplaySize =
                ImVec2(static_cast<float>(logical_width), static_cast<float>(logical_height));
        }
    }

    // Predpoklada aktivni ScopedGuiContext!
    void rebuildFonts() {
        if (!dx11_backend_ready || imgui_ctx == nullptr) return;
        ImGui_ImplDX11_InvalidateDeviceObjects();
        ImGui::GetIO().Fonts->Clear();
        loadFonts(pixel_scale);
        applyImGuiStyle();
        ImGui_ImplDX11_CreateDeviceObjects();
        fonts_dirty = false;
    }

    // Predpoklada aktivni ScopedGuiContext!
    void applyPixelScale(float scale) {
        if (!std::isfinite(scale) || scale <= 0.f) return;
        if (std::fabs(scale - pixel_scale) < 1e-4f) return;
        pixel_scale = scale;
        const int target_phys_w =
            std::max(1, static_cast<int>(std::lround(static_cast<float>(logical_width) * pixel_scale)));
        const int target_phys_h =
            std::max(1, static_cast<int>(std::lround(static_cast<float>(logical_height) * pixel_scale)));
        if (hwnd != nullptr && IsWindow(hwnd)) {
            SetWindowPos(hwnd, nullptr, 0, 0, target_phys_w, target_phys_h,
                         SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        resizeSwapChain(target_phys_w, target_phys_h);
        if (in_frame) {
            fonts_dirty = true;
        } else {
            rebuildFonts();
        }
    }

    void updateTimer() {
        if (!attached || hwnd == nullptr || !IsWindow(hwnd) || timer_interval_ms == 0) return;
        if (paused) {
            if (timer_active) {
                KillTimer(hwnd, kRenderTimerId);
                timer_active = false;
            }
        } else {
            if (!timer_active) {
                timer_active = (SetTimer(hwnd, kRenderTimerId, timer_interval_ms, nullptr) != 0);
            }
        }
    }

    void dispatchSystemEvents() {
        if (system_events.empty()) return;
        std::vector<SystemEvent> events;
        events.swap(system_events);
        for (const SystemEvent& event : events) {
            switch (event.kind) {
                case SystemEventKind::WindowFocusGained: system_state.window_focused = true; break;
                case SystemEventKind::WindowFocusLost:   system_state.window_focused = false; break;
                case SystemEventKind::WindowMinimized:   system_state.window_minimized = true; break;
                case SystemEventKind::WindowRestored:    system_state.window_minimized = false; break;
                case SystemEventKind::SessionLocked:     system_state.session_locked = true; break;
                case SystemEventKind::SessionUnlocked:   system_state.session_locked = false; break;
                case SystemEventKind::NotificationClicked:
                case SystemEventKind::TrayItemSelected:  break;
            }
            if (system_handler) {
                const SystemEventHandler handler = system_handler;
                handler(event);
            }
        }
    }

    // Predpoklada aktivni ScopedGuiContext!
    Result<io::Image> captureImpl() {
        if (!attached || frame_info.index == 0 || !has_draw_data) {
            return makeError(ErrorCode::InvalidArgument,
                             "captureFrame: view is detached or no frame has been drawn yet");
        }
        ImDrawData* draw_data = ImGui::GetDrawData();
        if (draw_data == nullptr) {
            return makeError(ErrorCode::InvalidArgument, "captureFrame: no draw data available");
        }
        if (phys_width <= 0 || phys_height <= 0 || !renderer_owned || !context) {
            return makeError(ErrorCode::Device, "captureFrame: view has no active render surface");
        }

        Result<render::TargetId> created = renderer_owned->createTarget(phys_width, phys_height, false);
        if (!created.ok()) return created.error();
        const render::TargetId target = created.value();
        struct TargetGuard {
            render::IRenderer* renderer;
            render::TargetId   id;
            ~TargetGuard() {
                if (renderer != nullptr && id.valid()) renderer->destroyTarget(id);
            }
        } target_guard{renderer_owned.get(), target};

        ID3D11RenderTargetView* target_rtv = d3d11TargetRtv(*renderer_owned, target);
        if (target_rtv == nullptr) {
            return makeError(ErrorCode::Device, "captureFrame: missing offscreen RTV");
        }

        context->OMSetRenderTargets(1, &target_rtv, nullptr);
        D3D11_VIEWPORT vp{};
        vp.TopLeftX = 0.0f;
        vp.TopLeftY = 0.0f;
        vp.Width = static_cast<float>(phys_width);
        vp.Height = static_cast<float>(phys_height);
        vp.MinDepth = 0.0f;
        vp.MaxDepth = 1.0f;
        context->RSSetViewports(1, &vp);

        const ImVec4 clear = ImGui::ColorConvertU32ToFloat4(colorOf(palette().canvas_warm));
        const float clear_rgba[4] = {clear.x, clear.y, clear.z, 1.f};
        context->ClearRenderTargetView(target_rtv, clear_rgba);

        renderDrawDataScaled(draw_data, phys_width, phys_height);

        ID3D11RenderTargetView* restore_rtv = main_rtv.get();
        context->OMSetRenderTargets(1, &restore_rtv, nullptr);
        context->RSSetViewports(1, &vp);

        return renderer_owned->readTarget(target);
    }

    // Predpoklada aktivni ScopedGuiContext!
    bool renderFrameImpl() {
        if (!attached || quit || in_frame) return false;
        struct FrameGuard {
            bool& flag;
            explicit FrameGuard(bool& f) : flag(f) { flag = true; }
            ~FrameGuard() { flag = false; }
        } frame_guard(in_frame);

        const Clock::time_point frame_start = Clock::now();
        if (fonts_dirty) rebuildFonts();

        // 1. Pretazene soubory a systemove udalosti.
        if (!drops_ready.empty()) {
            std::vector<std::vector<std::string>> drops;
            drops.swap(drops_ready);
            for (const std::vector<std::string>& paths : drops) app->onDrop(paths);
        }
        dispatchSystemEvents();

        // 2. Odlozene funkce z minuleho snimku.
        if (!deferred.empty()) {
            std::vector<std::function<void()>> fns;
            fns.swap(deferred);
            for (std::function<void()>& fn : fns) fn();
        }

        // 3. Cekajici aktualizace obrazku z jinych vlaken.
        image_store->pumpUploads();

        // 4. Novy snimek ImGui.
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(static_cast<float>(logical_width), static_cast<float>(logical_height));
        io.DisplayFramebufferScale = ImVec2(pixel_scale, pixel_scale);
        if (io.DeltaTime <= 0.f) io.DeltaTime = 1.f / 60.f;
        ImGui::NewFrame();

        // 5. Casovac citlive schranky, hooky aplikace a kresleni.
        ++frame_info.index;
        frame_info.time = ImGui::GetTime();
        frame_info.delta = io.DeltaTime;
        if (sensitive_clipboard_pending && Clock::now() >= sensitive_clipboard_deadline) {
            const std::string target = sensitive_clipboard_value;
            sensitive_clipboard_pending = false;
            sensitive_clipboard_value.clear();
            if (!target.empty() && clipboardText() == target) setClipboardText("");
        }

        app->onFrameBegin(frame_info);
        ui->beginFrame(frame_info);
        app->draw(*ui);
        ui->endFrame();
        ImGui::Render();
        has_draw_data = true;

        // 6. Vykresleni do swapchainu.
        if (main_rtv && context && phys_width > 0 && phys_height > 0) {
            ID3D11RenderTargetView* rtv = main_rtv.get();
            context->OMSetRenderTargets(1, &rtv, nullptr);
            D3D11_VIEWPORT vp{};
            vp.TopLeftX = 0.0f;
            vp.TopLeftY = 0.0f;
            vp.Width = static_cast<float>(phys_width);
            vp.Height = static_cast<float>(phys_height);
            vp.MinDepth = 0.0f;
            vp.MaxDepth = 1.0f;
            context->RSSetViewports(1, &vp);

            const ImVec4 clear = ImGui::ColorConvertU32ToFloat4(colorOf(palette().canvas_warm));
            const float clear_rgba[4] = {clear.x, clear.y, clear.z, 1.f};
            context->ClearRenderTargetView(rtv, clear_rgba);

            renderDrawDataScaled(ImGui::GetDrawData(), phys_width, phys_height);
        }

        // 7. Snimek okna na zadost.
        if (!screenshot_path.empty()) {
            Result<io::Image> image = captureImpl();
            const Status saved = image.ok() ? io::savePng(io::nativeVfs(), screenshot_path, image.value())
                                            : image.error();
            if (saved.ok()) LOG_INFO("gui", "EmbeddedView screenshot saved: %s", screenshot_path.c_str());
            else LOG_ERROR("gui", "EmbeddedView screenshot failed (%s): %s", screenshot_path.c_str(),
                           errorText(saved).c_str());
            screenshot_path.clear();
        }

        frame_info.cpu_ms = millisecondsSince(frame_start);

        // 8. Prezentace.
        if (swap_chain) {
            const Clock::time_point present_start = Clock::now();
            const UINT sync = (spec.target_fps <= 0.f || using_warp)
                                  ? 0u
                                  : static_cast<UINT>(std::clamp(pacing.swap_interval, 0, 4));
            swap_chain->Present(sync, 0);
            frame_info.present_ms = millisecondsSince(present_start);
        }

        if (app->quitRequested()) quit = true;
        return !quit;
    }

    render::RendererStats detach() {
        if (detached) return final_stats;
        detached = true;
        attached = false;

        if (hwnd != nullptr && timer_active) {
            KillTimer(hwnd, kRenderTimerId);
            timer_active = false;
        }

        if (imgui_ctx != nullptr) {
            ScopedGuiContext guard(imgui_ctx, gui_state);

            if (app) app->onShutdown();
            system_handler = nullptr;
            app.reset();
            ui.reset();
            shared.releaseBrushTextures();
            shared.images = nullptr;
            shared.renderer = nullptr;
            image_store.reset();

            if (renderer_owned) {
                final_stats = renderer_owned->stats();
                if (final_stats.textures != 0 || final_stats.targets != 0 || final_stats.meshes != 0) {
                    LOG_WARN("gui", "EmbeddedView resource leak at detach: %d textures, %d targets, %d meshes",
                             final_stats.textures, final_stats.targets, final_stats.meshes);
                }
            }

            if (dx11_backend_ready) {
                ImGui_ImplDX11_Shutdown();
                dx11_backend_ready = false;
            }
            if (win32_backend_ready) {
                ImGui_ImplWin32_Shutdown();
                win32_backend_ready = false;
            }
        } else {
            if (app) app->onShutdown();
            system_handler = nullptr;
            app.reset();
            ui.reset();
            shared.releaseBrushTextures();
            shared.images = nullptr;
            shared.renderer = nullptr;
            image_store.reset();
            if (renderer_owned) final_stats = renderer_owned->stats();
        }

        if (imgui_ctx != nullptr) {
            ImGuiContext* prev = ImGui::GetCurrentContext();
            ImGui::DestroyContext(imgui_ctx);
            if (prev != imgui_ctx) ImGui::SetCurrentContext(prev);
            imgui_ctx = nullptr;
        }

        renderer_owned.reset();
        if (context) {
            ID3D11RenderTargetView* null_rtv = nullptr;
            context->OMSetRenderTargets(1, &null_rtv, nullptr);
            context->ClearState();
            context->Flush();
        }
        main_rtv.reset();
        swap_chain.reset();
        context.reset();
        device.reset();

        win_dialogs.setOwner(nullptr);
        if (hwnd != nullptr) {
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            if (IsWindow(hwnd)) DestroyWindow(hwnd);
            hwnd = nullptr;
        }

        return final_stats;
    }

    // ---- WndProc --------------------------------------------------------------------------------
    LRESULT handleMessage(HWND target_hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
        if (msg == WM_NCDESTROY) {
            SetWindowLongPtrW(target_hwnd, GWLP_USERDATA, 0);
            hwnd = nullptr;
            return DefWindowProcW(target_hwnd, msg, wparam, lparam);
        }

        if (imgui_ctx == nullptr) {
            return DefWindowProcW(target_hwnd, msg, wparam, lparam);
        }

        // KRITICKE: aktivovat izolovany kontext ImGui + GuiContextState JESTE PRED
        // ImGui_ImplWin32_WndProcHandler!
        ScopedGuiContext guard(imgui_ctx, gui_state);

        if (msg == WM_ERASEBKGND) return 1;

        if (msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN || msg == WM_MBUTTONDOWN) {
            if (GetFocus() != target_hwnd) SetFocus(target_hwnd);
        }

        const LRESULT imgui_res = ImGui_ImplWin32_WndProcHandler(target_hwnd, msg, wparam, lparam);

        // Prepocet fyzickych souradnic mysi z Win32 do logickych bodu pri DPI > 100 %.
        if (msg == WM_MOUSEMOVE && std::fabs(pixel_scale - 1.f) > 1e-4f) {
            const float lx = static_cast<float>(GET_X_LPARAM(lparam)) / pixel_scale;
            const float ly = static_cast<float>(GET_Y_LPARAM(lparam)) / pixel_scale;
            ImGui::GetIO().AddMousePosEvent(lx, ly);
        } else if (msg == WM_NCMOUSEMOVE && std::fabs(pixel_scale - 1.f) > 1e-4f) {
            POINT pt{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
            if (ScreenToClient(target_hwnd, &pt) != FALSE) {
                ImGui::GetIO().AddMousePosEvent(static_cast<float>(pt.x) / pixel_scale,
                                                static_cast<float>(pt.y) / pixel_scale);
            }
        }

        if (imgui_res != 0) return imgui_res;

        switch (msg) {
            case WM_TIMER:
                if (wparam == kRenderTimerId) {
                    if (attached && !paused && !quit && !in_frame) renderFrameImpl();
                    return 0;
                }
                break;

            case WM_PAINT: {
                PAINTSTRUCT ps{};
                BeginPaint(target_hwnd, &ps);
                EndPaint(target_hwnd, &ps);
                if (attached && spec.target_fps > 0.f && !paused && !quit && !in_frame) {
                    renderFrameImpl();
                }
                return 0;
            }

            case WM_SIZE:
                if (wparam == SIZE_MINIMIZED) {
                    system_events.push_back({SystemEventKind::WindowMinimized, {}});
                } else {
                    if (system_state.window_minimized) {
                        system_events.push_back({SystemEventKind::WindowRestored, {}});
                    }
                    const int new_w = static_cast<int>(LOWORD(lparam));
                    const int new_h = static_cast<int>(HIWORD(lparam));
                    if (new_w > 0 && new_h > 0 && (new_w != phys_width || new_h != phys_height)) {
                        logical_width =
                            std::max(1, static_cast<int>(std::lround(static_cast<float>(new_w) / pixel_scale)));
                        logical_height =
                            std::max(1, static_cast<int>(std::lround(static_cast<float>(new_h) / pixel_scale)));
                        resizeSwapChain(new_w, new_h);
                    }
                }
                return 0;

            case WM_DPICHANGED_AFTERPARENT: {
                const float new_scale = queryWindowPixelScale(target_hwnd);
                applyPixelScale(new_scale);
                return 0;
            }

            case WM_SETFOCUS:
                system_events.push_back({SystemEventKind::WindowFocusGained, {}});
                return 0;

            case WM_KILLFOCUS:
                system_events.push_back({SystemEventKind::WindowFocusLost, {}});
                return 0;

            case WM_SHOWWINDOW:
                system_state.window_visible = (wparam != FALSE);
                return 0;

            case WM_DROPFILES: {
                HDROP drop = reinterpret_cast<HDROP>(wparam);
                const UINT count = DragQueryFileW(drop, 0xFFFFFFFFu, nullptr, 0);
                std::vector<std::string> paths;
                paths.reserve(count);
                for (UINT i = 0; i < count; ++i) {
                    const UINT chars = DragQueryFileW(drop, i, nullptr, 0);
                    if (chars == 0) continue;
                    std::wstring buf(static_cast<size_t>(chars) + 1u, L'\0');
                    if (DragQueryFileW(drop, i, buf.data(), chars + 1u) > 0) {
                        paths.push_back(wideToUtf8(buf.c_str(), static_cast<int>(chars)));
                    }
                }
                DragFinish(drop);
                if (!paths.empty()) drops_ready.push_back(std::move(paths));
                return 0;
            }

            case WM_GETDLGCODE: {
                const ImGuiIO& io = ImGui::GetIO();
                if (io.WantTextInput || spec.capture_keyboard_when_idle ||
                    ImGui::GetTopMostAndVisiblePopupModal() != nullptr) {
                    return DLGC_WANTALLKEYS;
                }
                break;
            }

            case WM_KEYDOWN:
            case WM_KEYUP:
            case WM_SYSKEYDOWN:
            case WM_SYSKEYUP: {
                // Propousteni klaves do DAW: pokud se nepise do textoveho pole a pohled nezachytava
                // klavesnici v klidu (a nejde o Escape v aktivnim modalu), preposli rodici.
                const ImGuiIO& io = ImGui::GetIO();
                const bool modal_escape =
                    (wparam == VK_ESCAPE) && (ImGui::GetTopMostAndVisiblePopupModal() != nullptr);
                const bool pass_to_parent =
                    !io.WantTextInput && !spec.capture_keyboard_when_idle && !modal_escape;
                if (pass_to_parent && !forwarding_key) {
                    HWND parent = GetParent(target_hwnd);
                    if (parent != nullptr && IsWindow(parent)) {
                        forwarding_key = true;
                        const LRESULT res = SendMessageW(parent, msg, wparam, lparam);
                        forwarding_key = false;
                        return res;
                    }
                }
                return 0;
            }

            case WM_DESTROY:
                if (timer_active) {
                    KillTimer(target_hwnd, kRenderTimerId);
                    timer_active = false;
                }
                return 0;

            default:
                break;
        }
        return DefWindowProcW(target_hwnd, msg, wparam, lparam);
    }

    static LRESULT CALLBACK wndProc(HWND target_hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
        if (msg == WM_NCCREATE) {
            const auto* cs = reinterpret_cast<const CREATESTRUCTW*>(lparam);
            SetWindowLongPtrW(target_hwnd, GWLP_USERDATA,
                              reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
            return DefWindowProcW(target_hwnd, msg, wparam, lparam);
        }
        auto* self = reinterpret_cast<Impl*>(GetWindowLongPtrW(target_hwnd, GWLP_USERDATA));
        if (self == nullptr) return DefWindowProcW(target_hwnd, msg, wparam, lparam);
        return self->handleMessage(target_hwnd, msg, wparam, lparam);
    }
};

// ====== EmbeddedView =============================================================================

EmbeddedView::EmbeddedView() : impl_(std::make_unique<Impl>()) {}

EmbeddedView::~EmbeddedView() { impl_->detach(); }

Result<std::unique_ptr<EmbeddedView>> EmbeddedView::attach(NativeViewHandle parent,
                                                           const EmbeddedViewSpec& spec,
                                                           const AppFactory& make) {
    if (!parent.valid() || !IsWindow(static_cast<HWND>(parent.ptr))) {
        return makeError(ErrorCode::InvalidArgument, "EmbeddedView::attach: invalid parent HWND");
    }
    if (!util::isValidAppId(spec.app_id)) {
        return makeError(ErrorCode::InvalidArgument, "EmbeddedView::attach: invalid app_id");
    }
    if (spec.width <= 0 || spec.height <= 0 || spec.min_width < 0 || spec.min_height < 0) {
        return makeError(ErrorCode::InvalidArgument, "EmbeddedView::attach: dimensions must be positive");
    }
    if (!make) {
        return makeError(ErrorCode::InvalidArgument, "EmbeddedView::attach: empty application factory");
    }

    addLibraryTranslations();

    std::unique_ptr<EmbeddedView> view(new EmbeddedView());
    Impl& impl = *view->impl_;
    impl.spec = spec;
    impl.logical_width = spec.width;
    impl.logical_height = spec.height;

    HWND parent_hwnd = static_cast<HWND>(parent.ptr);
    impl.pixel_scale = queryWindowPixelScale(parent_hwnd);
    impl.phys_width = std::max(
        1, static_cast<int>(std::lround(static_cast<float>(impl.logical_width) * impl.pixel_scale)));
    impl.phys_height = std::max(
        1, static_cast<int>(std::lround(static_cast<float>(impl.logical_height) * impl.pixel_scale)));

    HINSTANCE hinst = currentModuleInstance();
    if (!ensureWindowClassRegistered(hinst, &Impl::wndProc)) {
        return makeError(ErrorCode::Device, "EmbeddedView::attach: RegisterClassExW failed");
    }

    impl.hwnd = CreateWindowExW(0, kEmbeddedWindowClass, L"",
                                WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 0, 0, impl.phys_width,
                                impl.phys_height, parent_hwnd, nullptr, hinst, &impl);
    if (impl.hwnd == nullptr) {
        return makeError(ErrorCode::Device, "EmbeddedView::attach: CreateWindowExW failed");
    }
    SetWindowLongPtrW(impl.hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&impl));
    impl.win_dialogs.setOwner(impl.hwnd);
    impl.system_state.window_visible = true;
    impl.system_state.window_focused = (GetFocus() == impl.hwnd);

    const Status d3d_status = impl.initD3D11();
    if (!d3d_status.ok()) {
        impl.detach();
        return d3d_status;
    }

    Result<std::unique_ptr<render::IRenderer>> created_renderer =
        createD3D11Renderer(impl.device.get(), impl.context.get());
    if (!created_renderer.ok()) {
        impl.detach();
        return created_renderer.error();
    }
    impl.renderer_owned = created_renderer.take();

    IMGUI_CHECKVERSION();
    impl.imgui_ctx = ImGui::CreateContext();
    if (impl.imgui_ctx == nullptr) {
        impl.detach();
        return makeError(ErrorCode::Internal, "EmbeddedView::attach: ImGui::CreateContext failed");
    }

    {
        ScopedGuiContext guard(impl.imgui_ctx, impl.gui_state);

        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.LogFilename = nullptr;
        io.DisplaySize =
            ImVec2(static_cast<float>(impl.logical_width), static_cast<float>(impl.logical_height));
        io.DisplayFramebufferScale = ImVec2(impl.pixel_scale, impl.pixel_scale);

        loadFonts(impl.pixel_scale);
        setUiScale(spec.ui_scale);
        setTheme(spec.theme);

        if (!ImGui_ImplWin32_Init(impl.hwnd)) {
            return makeError(ErrorCode::Device, "EmbeddedView::attach: ImGui_ImplWin32_Init failed");
        }
        impl.win32_backend_ready = true;

        if (!ImGui_ImplDX11_Init(impl.device.get(), impl.context.get())) {
            return makeError(ErrorCode::Device, "EmbeddedView::attach: ImGui_ImplDX11_Init failed");
        }
        impl.dx11_backend_ready = true;

        if (!ImGui_ImplDX11_CreateDeviceObjects()) {
            return makeError(ErrorCode::Device,
                             "EmbeddedView::attach: ImGui_ImplDX11_CreateDeviceObjects failed");
        }

        impl.image_store = std::make_unique<ImageStore>(*impl.renderer_owned);
        impl.shared.images = impl.image_store.get();
        impl.shared.renderer = impl.renderer_owned.get();
        impl.ui = std::make_unique<ImGuiUi>(impl.shared);

        impl.app = make(impl);
        if (!impl.app) {
            return makeError(ErrorCode::Internal,
                             "EmbeddedView::attach: application factory returned nullptr");
        }
    }

    impl.attached = true;
    if (spec.target_fps > 0.f) {
        impl.timer_interval_ms =
            static_cast<UINT>(std::max(1.0f, std::round(1000.0f / spec.target_fps)));
        impl.updateTimer();
    }

    LOG_INFO("gui", "EmbeddedView attached (%s): %dx%d logical (%dx%d px, scale %.2f, %s)",
             spec.app_id.c_str(), impl.logical_width, impl.logical_height, impl.phys_width,
             impl.phys_height, static_cast<double>(impl.pixel_scale),
             impl.using_warp ? "D3D11 WARP" : "D3D11 Hardware");
    return view;
}

render::RendererStats EmbeddedView::detach() { return impl_->detach(); }

bool EmbeddedView::isAttached() const noexcept { return impl_->attached; }

void EmbeddedView::setSize(int width, int height) {
    if (!impl_->attached || width <= 0 || height <= 0) return;
    width = std::max(width, impl_->spec.min_width);
    height = std::max(height, impl_->spec.min_height);
    if (impl_->imgui_ctx != nullptr) {
        ScopedGuiContext guard(impl_->imgui_ctx, impl_->gui_state);
        impl_->applySize(width, height);
    } else {
        impl_->applySize(width, height);
    }
}

void EmbeddedView::setPixelScale(float scale) {
    if (!impl_->attached || impl_->imgui_ctx == nullptr) return;
    ScopedGuiContext guard(impl_->imgui_ctx, impl_->gui_state);
    impl_->applyPixelScale(scale);
}

void EmbeddedView::setPaused(bool paused) {
    impl_->paused = paused;
    impl_->updateTimer();
}

bool EmbeddedView::isPaused() const noexcept { return impl_->paused; }

bool EmbeddedView::renderFrame() {
    if (!impl_->attached || impl_->imgui_ctx == nullptr) return false;
    ScopedGuiContext guard(impl_->imgui_ctx, impl_->gui_state);
    return impl_->renderFrameImpl();
}

AppServices& EmbeddedView::services() { return *impl_; }

render::IRenderer& EmbeddedView::renderer() { return *impl_->renderer_owned; }

const view::FrameInfo& EmbeddedView::lastFrame() const { return impl_->frame_info; }

render::PixelSize EmbeddedView::framePixelSize() const {
    return {impl_->phys_width, impl_->phys_height};
}

Result<io::Image> EmbeddedView::captureFrame() {
    if (!impl_->attached || impl_->imgui_ctx == nullptr) {
        return makeError(ErrorCode::InvalidArgument, "captureFrame: view is detached");
    }
    ScopedGuiContext guard(impl_->imgui_ctx, impl_->gui_state);
    return impl_->captureImpl();
}

std::optional<view::Box> EmbeddedView::lastBox(const std::string& id) const {
    if (!impl_->ui) return std::nullopt;
    if (impl_->imgui_ctx != nullptr) {
        ScopedGuiContext guard(impl_->imgui_ctx, impl_->gui_state);
        return impl_->ui->findBox(id);
    }
    return impl_->ui->findBox(id);
}

void EmbeddedView::injectMouseMove(view::Vec pos) {
    if (!impl_->attached || impl_->imgui_ctx == nullptr) return;
    ScopedGuiContext guard(impl_->imgui_ctx, impl_->gui_state);
    ImGui::GetIO().AddMousePosEvent(pos.x, pos.y);
}

void EmbeddedView::injectMouseButton(int button, bool down) {
    if (!impl_->attached || impl_->imgui_ctx == nullptr) return;
    if (button < 0 || button >= 3) return;
    ScopedGuiContext guard(impl_->imgui_ctx, impl_->gui_state);
    ImGui::GetIO().AddMouseButtonEvent(button, down);
}

void EmbeddedView::injectMouseWheel(float delta) {
    if (!impl_->attached || impl_->imgui_ctx == nullptr) return;
    ScopedGuiContext guard(impl_->imgui_ctx, impl_->gui_state);
    ImGui::GetIO().AddMouseWheelEvent(0.f, delta);
}

void EmbeddedView::injectKey(view::Key key, bool down) {
    if (!impl_->attached || impl_->imgui_ctx == nullptr) return;
    const ImGuiKey imgui_key = toImGuiKey(key);
    if (imgui_key == ImGuiKey_None) return;
    ScopedGuiContext guard(impl_->imgui_ctx, impl_->gui_state);
    ImGui::GetIO().AddKeyEvent(imgui_key, down);
}

void EmbeddedView::injectModifiers(uint8_t mods) {
    if (!impl_->attached || impl_->imgui_ctx == nullptr) return;
    ScopedGuiContext guard(impl_->imgui_ctx, impl_->gui_state);
    sendModsToImGui(ImGui::GetIO(), mods);
}

void EmbeddedView::injectText(const std::string& utf8) {
    if (!impl_->attached || impl_->imgui_ctx == nullptr) return;
    ScopedGuiContext guard(impl_->imgui_ctx, impl_->gui_state);
    ImGui::GetIO().AddInputCharactersUTF8(utf8.c_str());
}

void EmbeddedView::injectDrop(const std::vector<std::string>& paths) {
    if (!impl_->attached || paths.empty()) return;
    impl_->drops_ready.push_back(paths);
}

void EmbeddedView::injectSystemEvent(const SystemEvent& event) {
    if (!impl_->attached) return;
    impl_->system_events.push_back(event);
}

}  // namespace ithaca::gui

#endif  // _WIN32
