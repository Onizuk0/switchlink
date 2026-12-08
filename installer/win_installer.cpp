#include <initguid.h>
#include "win_mtp.hpp"
#include "win_strings.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <mutex>
#include <thread>

extern "C" {
extern const unsigned char sl_embedded_nro[];
extern const size_t sl_embedded_nro_size;
}

namespace {

constexpr int kW = 820, kH = 520;
constexpr UINT WM_INSTALL_DONE = WM_APP + 1;
enum class Screen { Language, WaitSwitch, ConfirmReinstall, Installing, Error, Success };

struct AppState {
    Screen screen = Screen::Language;
    int lang = 1; // Русский по умолчанию
    int mx = 0, my = 0;
    std::wstring err_msg;
    std::mutex tgt_mtx, wpd_mtx;
    win_mtp::Target shared_target{}, active_target{};
    std::atomic<bool> probe_active{false}, quit_worker{false}, reset_cache{false};
    std::thread worker, inst_thread;
    HFONT f_title = nullptr, f_body = nullptr, f_small = nullptr;
} g;

const RECT kBtnMain{270, 434, 550, 486};
const RECT kBtnLeft{150, 434, 390, 486};
const RECT kBtnRight{430, 434, 670, 486};

bool in_rect(int x, int y, const RECT& r) { return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom; }

void fill_box(HDC hdc, RECT r, COLORREF fill, COLORREF bdr) {
    RECT sh{r.left + 3, r.top + 5, r.right + 3, r.bottom + 5};
    HBRUSH bsh = CreateSolidBrush(RGB(4, 7, 14));
    FillRect(hdc, &sh, bsh); DeleteObject(bsh);
    HBRUSH bf = CreateSolidBrush(fill);
    FillRect(hdc, &r, bf); DeleteObject(bf);
    HBRUSH bb = CreateSolidBrush(bdr);
    FrameRect(hdc, &r, bb); DeleteObject(bb);
}

void draw_txt(HDC hdc, HFONT font, const std::wstring& s, RECT r, COLORREF col, UINT fmt) {
    if (s.empty()) return;
    SelectObject(hdc, font);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, col);
    DrawTextW(hdc, s.c_str(), -1, &r, fmt);
}

void start_install(HWND hwnd, win_mtp::Target tgt, bool clean) {
    if (g.inst_thread.joinable()) g.inst_thread.join();
    g.active_target = tgt;
    g.screen = Screen::Installing;
    g.probe_active.store(false);
    g.inst_thread = std::thread([hwnd, tgt, clean]() {
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        std::wstring err;
        bool ok = false;
        {
            std::lock_guard<std::mutex> lk(g.wpd_mtx);
            ok = win_mtp::install_nro(tgt, sl_embedded_nro, sl_embedded_nro_size, clean, err);
        }
        {
            std::lock_guard<std::mutex> lk(g.tgt_mtx);
            g.err_msg = err;
        }
        CoUninitialize();
        PostMessageW(hwnd, WM_INSTALL_DONE, ok ? 1 : 0, 0);
    });
}

void render_ui(HDC hdc) {
    RECT full{0, 0, kW, kH}, hdr{0, 0, kW, 72}, ftr{0, 412, kW, kH};
    HBRUSH bbg = CreateSolidBrush(RGB(10, 16, 28)), bhf = CreateSolidBrush(RGB(6, 10, 18));
    FillRect(hdc, &full, bbg); FillRect(hdc, &hdr, bhf); FillRect(hdc, &ftr, bhf);
    DeleteObject(bbg); DeleteObject(bhf);

    const COLORREF cWhite = RGB(242, 246, 255), cMuted = RGB(156, 174, 202);
    const COLORREF cBlue = RGB(46, 124, 246), cBlueH = RGB(76, 155, 255);
    const COLORREF cGreen = RGB(64, 198, 120), cGreenD = RGB(46, 168, 98), cRed = RGB(210, 58, 68);
    const COLORREF cCard = RGB(22, 34, 56), cBdr = RGB(70, 100, 148), cFoc = RGB(120, 200, 255), cWarn = RGB(252, 202, 82);
    const UiStrings& tr = kStr[g.lang];
    const DWORD now = GetTickCount();

    win_mtp::Target target;
    std::wstring err;
    {
        std::lock_guard<std::mutex> lk(g.tgt_mtx);
        target = g.shared_target;
        err = g.err_msg;
    }

    auto draw_dots = [&](int bx, int by) {
        float t = now * 0.0065f;
        HBRUSH bd = CreateSolidBrush(RGB(100, 195, 255));
        for (int d = 0; d < 3; ++d) {
            float bounce = std::max(0.0f, std::sin(t - d * 0.85f));
            int dy = by - static_cast<int>(bounce * 12.0f), dx = bx + d * 18;
            RECT dot{dx, dy, dx + 10, dy + 10};
            FillRect(hdc, &dot, bd);
        }
        DeleteObject(bd);
    };

    if (g.screen == Screen::Language) {
        draw_txt(hdc, g.f_title, u8w(tr.title_lang), hdr, cWhite, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        for (int i = 0; i < 8; ++i) {
            int x = 70 + (i % 4) * 174, y = 118 + (i / 4) * 124;
            RECT lr{x, y, x + 158, y + 104};
            bool sel = (i == g.lang), hov = in_rect(g.mx, g.my, lr);
            fill_box(hdc, lr, sel ? RGB(38, 68, 116) : (hov ? RGB(28, 44, 72) : cCard), sel ? cFoc : cBdr);
            draw_txt(hdc, g.f_body, u8w(kStr[i].lang_name), lr, sel ? cWhite : cMuted, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        fill_box(hdc, kBtnMain, in_rect(g.mx, g.my, kBtnMain) ? cBlueH : cBlue, cFoc);
        draw_txt(hdc, g.f_body, u8w(tr.btn_next), kBtnMain, cWhite, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    } else if (g.screen == Screen::WaitSwitch) {
        draw_txt(hdc, g.f_title, u8w(tr.title_wait), hdr, cWhite, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        RECT box{60, 88, 760, 280};
        fill_box(hdc, box, cCard, cBdr);
        draw_txt(hdc, g.f_body, u8w(tr.step1), RECT{86, 102, 734, 152}, cWhite, DT_LEFT | DT_WORDBREAK);
        draw_txt(hdc, g.f_body, u8w(tr.step2), RECT{86, 158, 734, 208}, cWhite, DT_LEFT | DT_WORDBREAK);
        draw_txt(hdc, g.f_body, u8w(tr.step3), RECT{86, 214, 734, 272}, cFoc, DT_LEFT | DT_WORDBREAK);

        RECT st{60, 296, 760, 392};
        fill_box(hdc, st, target.found ? RGB(18, 48, 36) : RGB(16, 26, 44), target.found ? cGreen : cBdr);
        if (!target.found) {
            draw_dots(104, 348);
            draw_txt(hdc, g.f_body, u8w(tr.status_waiting), RECT{176, 300, 740, 388}, cMuted, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        } else {
            RECT okb{96, 324, 136, 364};
            fill_box(hdc, okb, cGreen, cWhite);
            draw_txt(hdc, g.f_body, L"OK", okb, RGB(10, 24, 16), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            draw_txt(hdc, g.f_body, u8w(tr.status_found), RECT{160, 310, 740, 344}, cGreen, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            draw_txt(hdc, g.f_small, target.label, RECT{160, 346, 740, 378}, cWhite, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        }
        fill_box(hdc, kBtnLeft, in_rect(g.mx, g.my, kBtnLeft) ? RGB(40, 58, 88) : cCard, cBdr);
        draw_txt(hdc, g.f_body, u8w(tr.btn_back), kBtnLeft, cWhite, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        if (target.found) {
            fill_box(hdc, kBtnRight, in_rect(g.mx, g.my, kBtnRight) ? cGreen : cGreenD, cWhite);
            draw_txt(hdc, g.f_body, u8w(tr.btn_install), kBtnRight, cWhite, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
    } else if (g.screen == Screen::ConfirmReinstall) {
        draw_txt(hdc, g.f_title, u8w(tr.title_exists), hdr, cWarn, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        RECT box{70, 130, 750, 330};
        fill_box(hdc, box, cCard, cWarn);
        draw_txt(hdc, g.f_body, u8w(tr.exists_desc), RECT{100, 175, 720, 255}, cWhite, DT_CENTER | DT_WORDBREAK);
        std::wstring ptxt = target.is_mtp ? L"SD:/switch/switchlink" : (target.fs_root + L"switch\\switchlink");
        draw_txt(hdc, g.f_small, ptxt, RECT{100, 265, 720, 305}, cMuted, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        fill_box(hdc, kBtnLeft, in_rect(g.mx, g.my, kBtnLeft) ? RGB(40, 58, 88) : cCard, cBdr);
        draw_txt(hdc, g.f_body, u8w(tr.btn_back), kBtnLeft, cWhite, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        fill_box(hdc, kBtnRight, in_rect(g.mx, g.my, kBtnRight) ? cBlueH : cBlue, cFoc);
        draw_txt(hdc, g.f_body, u8w(tr.btn_reinstall), kBtnRight, cWhite, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    } else if (g.screen == Screen::Installing) {
        draw_txt(hdc, g.f_title, u8w(tr.status_installing), hdr, cFoc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        RECT box{70, 140, 750, 320};
        fill_box(hdc, box, cCard, cFoc);
        draw_dots(387, 218);
        draw_txt(hdc, g.f_body, u8w(tr.status_installing), RECT{100, 245, 720, 290}, cWhite, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    } else if (g.screen == Screen::Error) {
        draw_txt(hdc, g.f_title, u8w(tr.title_error), hdr, cRed, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        RECT box{70, 130, 750, 330};
        fill_box(hdc, box, RGB(44, 18, 24), cRed);
        draw_txt(hdc, g.f_body, err, RECT{100, 180, 720, 290}, cWhite, DT_CENTER | DT_WORDBREAK);
        fill_box(hdc, kBtnMain, in_rect(g.mx, g.my, kBtnMain) ? cBlueH : cBlue, cFoc);
        draw_txt(hdc, g.f_body, u8w(tr.btn_back), kBtnMain, cWhite, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    } else if (g.screen == Screen::Success) {
        draw_txt(hdc, g.f_title, u8w(tr.title_done), hdr, cGreen, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        RECT box{70, 130, 750, 330};
        fill_box(hdc, box, RGB(18, 48, 36), cGreen);
        draw_txt(hdc, g.f_body, u8w(tr.done_desc), RECT{100, 195, 720, 290}, cWhite, DT_CENTER | DT_WORDBREAK);
        fill_box(hdc, kBtnMain, in_rect(g.mx, g.my, kBtnMain) ? cGreen : cGreenD, cWhite);
        draw_txt(hdc, g.f_body, u8w(tr.btn_finish), kBtnMain, cWhite, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}

LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_ERASEBKGND: return 1;
    case WM_TIMER: InvalidateRect(hwnd, nullptr, FALSE); return 0;
    case WM_MOUSEMOVE:
        g.mx = static_cast<int>(static_cast<short>(LOWORD(lp)));
        g.my = static_cast<int>(static_cast<short>(HIWORD(lp)));
        return 0;
    case WM_INSTALL_DONE:
        g.screen = (wp == 1) ? Screen::Success : Screen::Error;
        if (wp != 1) {
            std::lock_guard<std::mutex> lk(g.tgt_mtx);
            g.shared_target = {};
            g.reset_cache.store(true);
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_LBUTTONDOWN: {
        int x = static_cast<int>(static_cast<short>(LOWORD(lp)));
        int y = static_cast<int>(static_cast<short>(HIWORD(lp)));
        win_mtp::Target target;
        { std::lock_guard<std::mutex> lk(g.tgt_mtx); target = g.shared_target; }

        if (g.screen == Screen::Language) {
            for (int i = 0; i < 8; ++i) {
                RECT lr{70 + (i % 4) * 174, 118 + (i / 4) * 124, 228 + (i % 4) * 174, 222 + (i / 4) * 124};
                if (in_rect(x, y, lr)) g.lang = i;
            }
            if (in_rect(x, y, kBtnMain)) { g.screen = Screen::WaitSwitch; g.probe_active.store(true); }
        } else if (g.screen == Screen::WaitSwitch) {
            if (in_rect(x, y, kBtnLeft)) { g.screen = Screen::Language; g.probe_active.store(false); }
            else if (target.found && in_rect(x, y, kBtnRight)) {
                g.probe_active.store(false);
                bool exists = false;
                { std::lock_guard<std::mutex> lk(g.wpd_mtx); exists = win_mtp::exists_install(target); }
                if (exists) { g.active_target = target; g.screen = Screen::ConfirmReinstall; }
                else start_install(hwnd, target, false);
            }
        } else if (g.screen == Screen::ConfirmReinstall) {
            if (in_rect(x, y, kBtnLeft)) { g.screen = Screen::WaitSwitch; g.probe_active.store(true); }
            else if (in_rect(x, y, kBtnRight)) start_install(hwnd, g.active_target, true);
        } else if (g.screen == Screen::Error) {
            if (in_rect(x, y, kBtnMain)) { g.screen = Screen::WaitSwitch; g.probe_active.store(true); }
        } else if (g.screen == Screen::Success) {
            if (in_rect(x, y, kBtnMain)) PostQuitMessage(0);
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC hdc = BeginPaint(hwnd, &ps);
        HDC mem = CreateCompatibleDC(hdc);
        HBITMAP bmp = CreateCompatibleBitmap(hdc, kW, kH);
        HGDIOBJ old = SelectObject(mem, bmp);
        render_ui(mem);
        BitBlt(hdc, 0, 0, kW, kH, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old); DeleteObject(bmp); DeleteDC(mem);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int nShow) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    g.f_title = CreateFontW(28, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g.f_body  = CreateFontW(20, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g.f_small = CreateFontW(16, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");

    WNDCLASSW wc{};
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"SwitchLinkInstallerWnd";
    RegisterClassW(&wc);

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT rc{0, 0, kW, kH};
    AdjustWindowRect(&rc, style, FALSE);
    int ww = rc.right - rc.left, wh = rc.bottom - rc.top;
    int sx = (GetSystemMetrics(SM_CXSCREEN) - ww) / 2, sy = (GetSystemMetrics(SM_CYSCREEN) - wh) / 2;
    HWND hwnd = CreateWindowW(wc.lpszClassName, L"SwitchLink Installer", style, sx, sy, ww, wh, nullptr, nullptr, hInst, nullptr);
    ShowWindow(hwnd, nShow);
    SetTimer(hwnd, 1, 25, nullptr);

    g.worker = std::thread([]() {
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        win_mtp::Target cached{};
        while (!g.quit_worker.load()) {
            if (g.reset_cache.exchange(false)) cached = {};
            if (g.probe_active.load()) {
                win_mtp::Target d = win_mtp::detect_fs();
                if (!d.found) {
                    auto ids = win_mtp::list_wpd_switch_ids();
                    bool still = cached.found && std::find(ids.begin(), ids.end(), cached.device_id) != ids.end();
                    if (still) {
                        d = cached;
                    } else {
                        cached = {};
                        for (const auto& id : ids) {
                            std::lock_guard<std::mutex> lk(g.wpd_mtx);
                            auto p = win_mtp::probe_mtp(id);
                            if (p.found) { cached = p; d = p; break; }
                        }
                    }
                } else {
                    cached = {};
                }
                std::lock_guard<std::mutex> lk(g.tgt_mtx);
                g.shared_target = std::move(d);
            }
            for (int i = 0; i < 8 && !g.quit_worker.load(); ++i)
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        CoUninitialize();
    });

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    g.quit_worker.store(true);
    if (g.worker.joinable()) g.worker.join();
    if (g.inst_thread.joinable()) g.inst_thread.join();
    DeleteObject(g.f_title); DeleteObject(g.f_body); DeleteObject(g.f_small);
    CoUninitialize();
    return 0;
}
