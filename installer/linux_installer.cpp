#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>
#include "linux_mtp.hpp"

namespace fs = std::filesystem;

extern "C" {
extern const unsigned char sl_embedded_nro[];
extern const size_t sl_embedded_nro_size;
extern const unsigned char sl_embedded_font[];
extern const size_t sl_embedded_font_size;
extern const unsigned char sl_embedded_cjk_font[];
extern const size_t sl_embedded_cjk_font_size;
}

struct UiStrings {
    const char *lang_name, *title_lang, *btn_next, *title_wait, *step1, *step2, *step3;
    const char *status_waiting, *status_found, *btn_install, *title_exists, *exists_desc;
    const char *btn_reinstall, *btn_back, *title_error, *title_done, *done_desc, *btn_finish;
};

static const UiStrings kStr[8] = {
    {"English", "Select Installer Language", "Next  ->", "Connect Nintendo Switch",
     "1. Connect your Nintendo Switch to the PC via USB cable.",
     "2. Open hbmenu on Switch (Album / Applet mode works too).",
     "3. Launch DBI -> select 'Run MTP responder' (or mount SD card).",
     "Waiting for Nintendo Switch", "Nintendo Switch detected!", "Install SwitchLink",
     "SwitchLink is Already Installed", "Delete existing 'switch/switchlink' folder completely and reinstall?",
     "Reinstall (Clean)", "<- Back", "Installation Failed",
     "Installation Complete!", "SwitchLink has been installed to SD:/switch/switchlink/switchlink.nro", "Finish"},
    {"Русский", "Выберите язык установщика", "Далее  ->", "Подключите Nintendo Switch",
     "1. Подключите Nintendo Switch к ПК проводом USB.",
     "2. Откройте hbmenu на консоли (подойдёт даже режим Альбома / апплет).",
     "3. Запустите DBI -> выберите «Run MTP responder» (или подключите SD-карту).",
     "Ожидание подключения Nintendo Switch", "Nintendo Switch успешно обнаружен!", "Установить",
     "SwitchLink уже установлен", "Удалить существующую папку «switch/switchlink» полностью и переустановить?",
     "Переустановить", "<- Назад", "Ошибка установки",
     "Установка завершена!", "SwitchLink успешно установлен по пути SD:/switch/switchlink/switchlink.nro", "Готово"},
    {"Español", "Seleccione el idioma", "Siguiente  ->", "Conecte Nintendo Switch",
     "1. Conecte su Nintendo Switch al PC por cable USB.",
     "2. Abra hbmenu en la consola (el modo Álbum también sirve).",
     "3. Inicie DBI -> elija 'Run MTP responder' (o conecte la tarjeta SD).",
     "Esperando conexión de Nintendo Switch", "¡Nintendo Switch detectado!", "Instalar",
     "SwitchLink ya está instalado", "¿Eliminar la carpeta 'switch/switchlink' por completo y reinstalar?",
     "Reinstalar", "<- Atrás", "Error de instalación",
     "¡Instalación completada!", "Instalado en SD:/switch/switchlink/switchlink.nro", "Finalizar"},
    {"Deutsch", "Sprache wählen", "Weiter  ->", "Nintendo Switch verbinden",
     "1. Verbinden Sie die Nintendo Switch per USB-Kabel mit dem PC.",
     "2. Öffnen Sie hbmenu auf der Konsole (Album-/Applet-Modus reicht aus).",
     "3. Starten Sie DBI -> 'Run MTP responder' wählen (oder SD-Karte verbinden).",
     "Warte auf Nintendo Switch", "Nintendo Switch erkannt!", "Installieren",
     "Bereits installiert", "Ordner 'switch/switchlink' vollständig löschen und neu installieren?",
     "Neu installieren", "<- Zurück", "Installationsfehler",
     "Installation abgeschlossen!", "Installiert unter SD:/switch/switchlink/switchlink.nro", "Fertig"},
    {"Português", "Selecione o idioma", "Avançar  ->", "Conecte o Nintendo Switch",
     "1. Conecte o Nintendo Switch ao PC via cabo USB.",
     "2. Abra o hbmenu no console (o modo Álbum também funciona).",
     "3. Abra o DBI -> selecione 'Run MTP responder' (ou monte o cartão SD).",
     "Aguardando conexão do Nintendo Switch", "Nintendo Switch detectado!", "Instalar",
     "SwitchLink já instalado", "Excluir a pasta 'switch/switchlink' completamente e reinstalar?",
     "Reinstalar", "<- Voltar", "Erro na instalação",
     "Instalação concluída!", "Instalado em SD:/switch/switchlink/switchlink.nro", "Concluir"},
    {"中文 (简体)", "选择安装语言", "下一步  ->", "连接 Nintendo Switch",
     "1. 使用 USB 数据线将 Nintendo Switch 连接到电脑。",
     "2. 在主机上打开 hbmenu（相册 / 小程序模式均可）。",
     "3. 启动 DBI -> 选择 “Run MTP responder”（或挂载 SD 卡）。",
     "正在等待 Nintendo Switch 连接", "已检测到 Nintendo Switch！", "开始安装",
     "SwitchLink 已安装", "是否完全删除现有的 switch/switchlink 文件夹并重新安装？",
     "重新安装", "<- 返回", "安装失败",
     "安装成功！", "已安装至 SD:/switch/switchlink/switchlink.nro", "完成"},
    {"日本語", "言語を選択してください", "次へ  ->", "Nintendo Switch を接続",
     "1. Nintendo Switch を USB ケーブルで PC に接続します。",
     "2. 本体の hbmenu を開きます（アルバムモードでもOK）。",
     "3. DBI を起動 ->「Run MTP responder」を選択（またはSDカード接続）。",
     "Nintendo Switch の接続を待機中", "Nintendo Switch を検出しました！", "インストール",
     "既にインストールされています", "既存の switch/switchlink フォルダを完全に削除して再インストールしますか？",
     "再インストール", "<- 戻る", "インストール失敗",
     "インストール完了！", "SD:/switch/switchlink/switchlink.nro にインストールされました", "完了"},
    {"한국어", "설치 언어 선택", "다음  ->", "Nintendo Switch 연결",
     "1. USB 케이블로 Nintendo Switch를 PC에 연결하세요.",
     "2. 콘솔에서 hbmenu를 엽니다 (앨범 모드도 가능).",
     "3. DBI 실행 -> 'Run MTP responder' 선택 (또는 SD 카드 연결).",
     "Nintendo Switch 연결 대기 중", "Nintendo Switch 감지됨!", "설치하기",
     "이미 설치되어 있습니다", "기존 'switch/switchlink' 폴더를 완전히 삭제하고 다시 설치하시겠습니까?",
     "다시 설치", "<- 뒤로", "설치 오류",
     "설치 완료!", "SD:/switch/switchlink/switchlink.nro 경로에 설치되었습니다", "완료"}
};

struct DetectedTarget {
    bool found = false;
    bool use_libmtp = false;
    int usb_bus = 0;
    int usb_dev = 0;
    std::string label;
    fs::path sd_root;
};

static int run_host_cmd(const std::string& cmd) {
    const char* orig = std::getenv("SL_ORIG_LD_LIBRARY_PATH");
    std::string full = (orig && *orig)
        ? (std::string("LD_LIBRARY_PATH=\"$SL_ORIG_LD_LIBRARY_PATH\" ") + cmd)
        : ("env -u LD_LIBRARY_PATH " + cmd);
    return std::system(full.c_str());
}

static std::string read_first_line(const fs::path& p) {
    std::ifstream in(p);
    std::string s;
    if (in.is_open()) std::getline(in, s);
    return s;
}

static bool is_switch_sd_root(const fs::path& p) {
    std::error_code ec;
    if (!fs::is_directory(p, ec)) return false;
    return fs::is_directory(p / "switch", ec) || fs::is_directory(p / "atmosphere", ec) ||
           fs::exists(p / "hbmenu.nro", ec);
}

// Find Nintendo Switch USB (057e), release kiod6/kio_mtp lock if needed, and mount via gio
static bool has_gvfs_mtp_daemon() {
    std::error_code ec;
    return fs::exists("/usr/libexec/gvfsd-mtp", ec) ||
           fs::exists("/usr/lib/gvfsd-mtp", ec) ||
           fs::exists("/usr/lib/gvfs/gvfsd-mtp", ec);
}

static bool find_switch_usb(int& out_bus, int& out_dev) {
    std::error_code ec;
    fs::path sys_usb("/sys/bus/usb/devices");
    if (!fs::is_directory(sys_usb, ec)) return false;
    for (const auto& d : fs::directory_iterator(sys_usb, ec)) {
        if (read_first_line(d.path() / "idVendor") != "057e") continue;
        int bus = std::atoi(read_first_line(d.path() / "busnum").c_str());
        int dev = std::atoi(read_first_line(d.path() / "devnum").c_str());
        if (bus > 0 && dev > 0) { out_bus = bus; out_dev = dev; return true; }
    }
    return false;
}

static void automount_switch_usb_mtp() {
    if (!has_gvfs_mtp_daemon()) return;
    std::error_code ec;
    fs::path sys_usb("/sys/bus/usb/devices");
    if (!fs::is_directory(sys_usb, ec)) return;
    for (const auto& d : fs::directory_iterator(sys_usb, ec)) {
        if (read_first_line(d.path() / "idVendor") != "057e") continue;
        std::string bus_s = read_first_line(d.path() / "busnum");
        std::string dev_s = read_first_line(d.path() / "devnum");
        if (bus_s.empty() || dev_s.empty()) continue;
        int bus = std::atoi(bus_s.c_str()), dev = std::atoi(dev_s.c_str());
        if (bus <= 0 || dev <= 0) continue;

        char uri[128], host_prefix[128];
        std::snprintf(uri, sizeof(uri), "mtp://[usb:%03d,%03d]/", bus, dev);
        std::snprintf(host_prefix, sizeof(host_prefix), "mtp:host=%%5Busb%%3A%03d%%2C%03d%%5D", bus, dev);

        fs::path gvfs_path = fs::path("/run/user") / std::to_string(getuid()) / "gvfs" / host_prefix;
        bool has_children = false;
        if (fs::is_directory(gvfs_path, ec)) {
            for (const auto& _ : fs::directory_iterator(gvfs_path, ec)) { (void)_; has_children = true; break; }
        }
        if (!has_children) {
            std::string cmd = std::string("gio mount \"") + uri + "\" >/dev/null 2>&1";
            if (run_host_cmd(cmd) != 0) {
                // Release KDE kiod6 / kio_mtp lock and retry gio mount
                int r1 = run_host_cmd("killall -q kiod6 kiod5 kio_mtp >/dev/null 2>&1"); (void)r1;
                usleep(200000);
                int r2 = run_host_cmd(cmd); (void)r2;
            }
        }
    }
}

static DetectedTarget detect_switch() {
    std::error_code ec;
    fs::path gvfs = fs::path("/run/user") / std::to_string(getuid()) / "gvfs";
    if (fs::is_directory(gvfs, ec)) {
        for (const auto& m : fs::directory_iterator(gvfs, ec)) {
            const std::string mname = m.path().filename().string();
            if (mname.rfind("mtp:", 0) != 0 || !fs::is_directory(m.path(), ec)) continue;
            fs::path fallback_sd;
            std::string fallback_name;
            for (const auto& sub : fs::directory_iterator(m.path(), ec)) {
                const std::string sname = sub.path().filename().string();
                // Skip DBI's virtual "5: SD Card install" / "6: NAND install" folders
                if (sname.find("install") != std::string::npos || sname.find("Install") != std::string::npos) continue;
                if (is_switch_sd_root(sub.path())) {
                    return {true, false, 0, 0, "MTP (DBI): " + sname, sub.path()};
                }
                if (sname == "1: SD Card" || sname == "SD Card" || sname == "External SD Card" ||
                    sname.find("SD Card") != std::string::npos) {
                    fallback_sd = sub.path();
                    fallback_name = sname;
                }
            }
            if (!fallback_sd.empty()) {
                return {true, false, 0, 0, "MTP (DBI): " + fallback_name, fallback_sd};
            }
        }
    }
    const char* user = std::getenv("USER");
    std::vector<fs::path> roots = {"/media", "/mnt"};
    if (user && *user) {
        roots.insert(roots.begin(), fs::path("/run/media") / user);
        roots.insert(roots.begin() + 1, fs::path("/media") / user);
    }
    for (const auto& r : roots) {
        if (!fs::is_directory(r, ec)) continue;
        for (const auto& d : fs::directory_iterator(r, ec)) {
            if (is_switch_sd_root(d.path())) {
                return {true, false, 0, 0, "SD Card: " + d.path().string(), d.path()};
            }
        }
    }
    return {};
}

static bool perform_install(const DetectedTarget& target, bool clean_reinstall, std::string& out_err) {
    if (target.use_libmtp) {
        return sl_mtp::install_nro(target.usb_bus, target.usb_dev, sl_embedded_nro, sl_embedded_nro_size, clean_reinstall, out_err);
    }
    const fs::path& sd_root = target.sd_root;
    std::error_code ec;
    if (!fs::exists(sd_root, ec)) {
        out_err = "Switch disconnected / SD root not accessible.";
        return false;
    }
    fs::path app_dir = sd_root / "switch" / "switchlink";
    fs::path nro_dst = app_dir / "switchlink.nro";

    fs::create_directories(app_dir, ec);
    if (ec) {
        out_err = "Could not create SwitchLink directory: " + ec.message();
        return false;
    }
    fs::remove(nro_dst, ec);
    if (ec) {
        out_err = "Could not remove the previous switchlink.nro: " + ec.message();
        return false;
    }
    {
        std::ofstream out(nro_dst, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(sl_embedded_nro), static_cast<std::streamsize>(sl_embedded_nro_size));
        out.close();
        if (!out || fs::file_size(nro_dst, ec) != sl_embedded_nro_size || ec) {
            fs::remove(nro_dst, ec);
            out_err = "Could not write the complete update to the SD card.";
            return false;
        }
    }
    {
        std::ifstream installed(nro_dst, std::ios::binary);
        std::array<char, 64 * 1024> buffer;
        size_t offset = 0;
        while (installed && offset < sl_embedded_nro_size) {
            const auto count = std::min(buffer.size(), sl_embedded_nro_size - offset);
            if (!installed.read(buffer.data(), static_cast<std::streamsize>(count)) ||
                std::memcmp(buffer.data(), sl_embedded_nro + offset, count) != 0) {
                break;
            }
            offset += count;
        }
        if (offset != sl_embedded_nro_size || installed.peek() != std::char_traits<char>::eof() ||
            !installed.eof() || installed.bad()) {
            installed.close();
            fs::remove(nro_dst, ec);
            out_err = "Could not verify switchlink.nro after writing it to the SD card.";
            return false;
        }
    }
    if (clean_reinstall) {
        for (fs::directory_iterator it(app_dir, ec), end; !ec && it != end; it.increment(ec)) {
            if (it->path() != nro_dst) fs::remove_all(it->path(), ec);
        }
        if (ec) {
            out_err = "SwitchLink was installed, but old data could not be removed: " + ec.message();
            return false;
        }
    }
    sync();
    return true;
}

enum class Screen { Language, WaitSwitch, ConfirmReinstall, Error, Success };

static void fill_card(SDL_Renderer* ren, SDL_Rect r, SDL_Color fill, SDL_Color border) {
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 90);
    SDL_Rect sh{r.x + 3, r.y + 5, r.w, r.h};
    SDL_RenderFillRect(ren, &sh);
    SDL_SetRenderDrawColor(ren, fill.r, fill.g, fill.b, fill.a);
    SDL_RenderFillRect(ren, &r);
    SDL_SetRenderDrawColor(ren, border.r, border.g, border.b, border.a);
    SDL_RenderDrawRect(ren, &r);
}

static int text_width(TTF_Font* font, const std::string& s) {
    int w = 0, h = 0;
    if (font && !s.empty()) TTF_SizeUTF8(font, s.c_str(), &w, &h);
    return w;
}

static void draw_txt(SDL_Renderer* ren, TTF_Font* font, const std::string& s, int x, int y, SDL_Color col, bool cx = false, bool cy = false) {
    if (!font || s.empty()) return;
    SDL_Surface* surf = TTF_RenderUTF8_Blended(font, s.c_str(), col);
    if (!surf) return;
    SDL_Texture* tex = SDL_CreateTextureFromSurface(ren, surf);
    SDL_Rect dst{cx ? x - surf->w / 2 : x, cy ? y - surf->h / 2 : y, surf->w, surf->h};
    SDL_FreeSurface(surf);
    if (tex) { SDL_RenderCopy(ren, tex, nullptr, &dst); SDL_DestroyTexture(tex); }
}

static int draw_txt_wrapped(SDL_Renderer* ren, TTF_Font* font, const std::string& text, int x, int y, int max_w, int line_step, SDL_Color col, bool cx = false) {
    if (!font || text.empty()) return y;
    if (text_width(font, text) <= max_w) {
        draw_txt(ren, font, text, cx ? x + max_w / 2 : x, y, col, cx, false);
        return y + line_step;
    }
    std::istringstream iss(text);
    std::string word, cur;
    int cur_y = y;
    while (iss >> word) {
        std::string cand = cur.empty() ? word : (cur + " " + word);
        if (text_width(font, cand) <= max_w || cur.empty()) {
            cur = std::move(cand);
        } else {
            draw_txt(ren, font, cur, cx ? x + max_w / 2 : x, cur_y, col, cx, false);
            cur_y += line_step;
            cur = word;
        }
    }
    if (!cur.empty()) {
        draw_txt(ren, font, cur, cx ? x + max_w / 2 : x, cur_y, col, cx, false);
        cur_y += line_step;
    }
    return cur_y;
}

static bool in_rect(int x, int y, SDL_Rect r) {
    return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h;
}

int main() {
    if (SDL_Init(SDL_INIT_VIDEO) != 0 || TTF_Init() != 0) return 1;
    SDL_Window* win = SDL_CreateWindow("SwitchLink Installer", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                       820, 520, SDL_WINDOW_SHOWN);
    SDL_Renderer* ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);

    struct FontSet { TTF_Font *title, *body, *small; };
    FontSet f_std{
        TTF_OpenFontRW(SDL_RWFromConstMem(sl_embedded_font, static_cast<int>(sl_embedded_font_size)), 1, 25),
        TTF_OpenFontRW(SDL_RWFromConstMem(sl_embedded_font, static_cast<int>(sl_embedded_font_size)), 1, 17),
        TTF_OpenFontRW(SDL_RWFromConstMem(sl_embedded_font, static_cast<int>(sl_embedded_font_size)), 1, 14)
    };
    FontSet f_cjk{
        TTF_OpenFontRW(SDL_RWFromConstMem(sl_embedded_cjk_font, static_cast<int>(sl_embedded_cjk_font_size)), 1, 25),
        TTF_OpenFontRW(SDL_RWFromConstMem(sl_embedded_cjk_font, static_cast<int>(sl_embedded_cjk_font_size)), 1, 17),
        TTF_OpenFontRW(SDL_RWFromConstMem(sl_embedded_cjk_font, static_cast<int>(sl_embedded_cjk_font_size)), 1, 14)
    };

    Screen screen = Screen::Language;
    int lang = 1; // Default: Русский
    std::string err_msg;
    int mx = 0, my = 0;

    // Background thread for lag-free USB/MTP auto-mounting & detection
    std::mutex tgt_mtx;
    DetectedTarget shared_target{};
    std::atomic<bool> probe_active{false};
    std::atomic<bool> quit_worker{false};
    std::thread worker([&]() {
        DetectedTarget cached_mtp{};
        while (!quit_worker.load()) {
            if (probe_active.load()) {
                automount_switch_usb_mtp();
                DetectedTarget d = detect_switch();
                if (!d.found) {
                    int bus = 0, dev = 0;
                    if (find_switch_usb(bus, dev)) {
                        if (cached_mtp.found && cached_mtp.usb_bus == bus && cached_mtp.usb_dev == dev) {
                            d = cached_mtp;
                        } else {
                            uint32_t sid = 0; std::string lbl;
                            if (sl_mtp::probe(bus, dev, sid, lbl)) {
                                cached_mtp = {true, true, bus, dev, lbl, {}};
                                d = cached_mtp;
                            }
                        }
                    } else {
                        cached_mtp = {};
                    }
                } else {
                    cached_mtp = {};
                }
                std::lock_guard<std::mutex> lk(tgt_mtx);
                shared_target = std::move(d);
            }
            for (int i = 0; i < 8 && !quit_worker.load(); ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        }
    });

    bool running = true;
    while (running) {
        const uint32_t now = SDL_GetTicks();
        probe_active.store(screen == Screen::WaitSwitch);
        DetectedTarget target;
        {
            std::lock_guard<std::mutex> lk(tgt_mtx);
            target = shared_target;
        }

        const FontSet& fs = (lang >= 5 && f_cjk.body) ? f_cjk : f_std;
        SDL_Rect btn_main{270, 434, 280, 52};
        SDL_Rect btn_left{150, 434, 240, 52};
        SDL_Rect btn_right{430, 434, 240, 52};

        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) running = false;
            else if (ev.type == SDL_MOUSEMOTION) { mx = ev.motion.x; my = ev.motion.y; }
            else if (ev.type == SDL_MOUSEBUTTONDOWN && ev.button.button == SDL_BUTTON_LEFT) {
                int x = ev.button.x, y = ev.button.y;
                if (screen == Screen::Language) {
                    for (int i = 0; i < 8; ++i) {
                        SDL_Rect lr{70 + (i % 4) * 174, 118 + (i / 4) * 124, 158, 104};
                        if (in_rect(x, y, lr)) lang = i;
                    }
                    if (in_rect(x, y, btn_main)) screen = Screen::WaitSwitch;
                } else if (screen == Screen::WaitSwitch) {
                    if (in_rect(x, y, btn_left)) screen = Screen::Language;
                    if (target.found && in_rect(x, y, btn_right)) {
                        std::error_code ec;
                        bool exists = target.use_libmtp
                            ? sl_mtp::exists_install(target.usb_bus, target.usb_dev)
                            : fs::exists(target.sd_root / "switch" / "switchlink", ec);
                        if (exists) {
                            screen = Screen::ConfirmReinstall;
                        } else {
                            if (perform_install(target, false, err_msg)) screen = Screen::Success;
                            else screen = Screen::Error;
                        }
                    }
                } else if (screen == Screen::ConfirmReinstall) {
                    if (in_rect(x, y, btn_left)) screen = Screen::WaitSwitch;
                    else if (in_rect(x, y, btn_right)) {
                        if (perform_install(target, true, err_msg)) screen = Screen::Success;
                        else screen = Screen::Error;
                    }
                } else if (screen == Screen::Error) {
                    if (in_rect(x, y, btn_main)) screen = Screen::WaitSwitch;
                } else if (screen == Screen::Success) {
                    if (in_rect(x, y, btn_main)) running = false;
                }
            }
        }

        const UiStrings& tr = kStr[lang];
        SDL_SetRenderDrawColor(ren, 10, 16, 28, 255);
        SDL_RenderClear(ren);
        SDL_SetRenderDrawColor(ren, 6, 10, 18, 255);
        SDL_Rect hdr{0, 0, 820, 72}, ftr{0, 412, 820, 108};
        SDL_RenderFillRect(ren, &hdr); SDL_RenderFillRect(ren, &ftr);

        const SDL_Color c_white{242, 246, 255, 255}, c_muted{156, 174, 202, 255};
        const SDL_Color c_blue{46, 124, 246, 255}, c_blue_h{76, 155, 255, 255};
        const SDL_Color c_green{64, 198, 120, 255}, c_red{210, 58, 68, 255};
        const SDL_Color c_card{22, 34, 56, 240}, c_bdr{70, 100, 148, 200}, c_bfoc{120, 200, 255, 255};

        if (screen == Screen::Language) {
            draw_txt(ren, fs.title, tr.title_lang, 410, 36, c_white, true, true);
            for (int i = 0; i < 8; ++i) {
                SDL_Rect lr{70 + (i % 4) * 174, 118 + (i / 4) * 124, 158, 104};
                bool sel = (i == lang), hov = in_rect(mx, my, lr);
                fill_card(ren, lr, sel ? SDL_Color{38, 68, 116, 250} : (hov ? SDL_Color{28, 44, 72, 245} : c_card),
                          sel ? c_bfoc : c_bdr);
                TTF_Font* lf = (i >= 5 && f_cjk.body) ? f_cjk.body : f_std.body;
                draw_txt(ren, lf, kStr[i].lang_name, lr.x + lr.w / 2, lr.y + lr.h / 2, sel ? c_white : c_muted, true, true);
            }
            fill_card(ren, btn_main, in_rect(mx, my, btn_main) ? c_blue_h : c_blue, c_bfoc);
            draw_txt(ren, fs.body, tr.btn_next, 410, 460, c_white, true, true);
        } else if (screen == Screen::WaitSwitch) {
            draw_txt(ren, fs.title, tr.title_wait, 410, 36, c_white, true, true);
            SDL_Rect box{60, 88, 700, 192};
            fill_card(ren, box, c_card, c_bdr);
            int cy = 106;
            cy = draw_txt_wrapped(ren, fs.body, tr.step1, 86, cy, 648, 24, c_white) + 12;
            cy = draw_txt_wrapped(ren, fs.body, tr.step2, 86, cy, 648, 24, c_white) + 12;
            draw_txt_wrapped(ren, fs.body, tr.step3, 86, cy, 648, 24, SDL_Color{120, 202, 255, 255});

            SDL_Rect st_box{60, 296, 700, 96};
            fill_card(ren, st_box, target.found ? SDL_Color{18, 48, 36, 245} : SDL_Color{16, 26, 44, 245},
                      target.found ? c_green : c_bdr);
            if (!target.found) {
                // Smooth 60 FPS 3 jumping dots indicator
                const float t = now * 0.0065f;
                for (int d = 0; d < 3; ++d) {
                    float bounce = std::max(0.0f, std::sin(t - d * 0.85f));
                    int dy = 348 - static_cast<int>(bounce * 12.0f);
                    int dx = 104 + d * 18;
                    SDL_SetRenderDrawColor(ren, 100, 195, 255, 255);
                    SDL_Rect dot{dx, dy, 10, 10};
                    SDL_RenderFillRect(ren, &dot);
                }
                draw_txt(ren, fs.body, tr.status_waiting, 176, 344, c_muted, false, true);
            } else {
                SDL_Rect ok_ind{96, 324, 40, 40};
                fill_card(ren, ok_ind, c_green, c_white);
                draw_txt(ren, f_std.body, "OK", 116, 344, SDL_Color{10, 24, 16, 255}, true, true);
                draw_txt(ren, fs.body, tr.status_found, 160, 330, c_green, false, true);
                draw_txt(ren, fs.small, target.label, 160, 360, c_white, false, true);
            }

            fill_card(ren, btn_left, in_rect(mx, my, btn_left) ? SDL_Color{40, 58, 88, 255} : c_card, c_bdr);
            draw_txt(ren, fs.body, tr.btn_back, btn_left.x + btn_left.w / 2, 460, c_white, true, true);
            if (target.found) {
                fill_card(ren, btn_right, in_rect(mx, my, btn_right) ? c_green : SDL_Color{46, 168, 98, 255}, c_white);
                draw_txt(ren, fs.body, tr.btn_install, btn_right.x + btn_right.w / 2, 460, c_white, true, true);
            }
        } else if (screen == Screen::ConfirmReinstall) {
            draw_txt(ren, fs.title, tr.title_exists, 410, 36, SDL_Color{252, 202, 82, 255}, true, true);
            SDL_Rect box{70, 130, 680, 200};
            fill_card(ren, box, c_card, SDL_Color{252, 202, 82, 255});
            draw_txt_wrapped(ren, fs.body, tr.exists_desc, 100, 180, 620, 26, c_white, true);
            draw_txt(ren, fs.small, (target.use_libmtp ? std::string("SD:/switch/switchlink") : (target.sd_root / "switch" / "switchlink").string()), 410, 275, c_muted, true, true);
            fill_card(ren, btn_left, in_rect(mx, my, btn_left) ? SDL_Color{40, 58, 88, 255} : c_card, c_bdr);
            draw_txt(ren, fs.body, tr.btn_back, btn_left.x + btn_left.w / 2, 460, c_white, true, true);
            fill_card(ren, btn_right, in_rect(mx, my, btn_right) ? c_blue_h : c_blue, c_bfoc);
            draw_txt(ren, fs.body, tr.btn_reinstall, btn_right.x + btn_right.w / 2, 460, c_white, true, true);
        } else if (screen == Screen::Error) {
            draw_txt(ren, fs.title, tr.title_error, 410, 36, c_red, true, true);
            SDL_Rect box{70, 130, 680, 200};
            fill_card(ren, box, SDL_Color{44, 18, 24, 245}, c_red);
            draw_txt_wrapped(ren, fs.body, err_msg, 100, 210, 620, 26, c_white, true);
            fill_card(ren, btn_main, in_rect(mx, my, btn_main) ? c_blue_h : c_blue, c_bfoc);
            draw_txt(ren, fs.body, tr.btn_back, 410, 460, c_white, true, true);
        } else if (screen == Screen::Success) {
            draw_txt(ren, fs.title, tr.title_done, 410, 36, c_green, true, true);
            SDL_Rect box{70, 130, 680, 200};
            fill_card(ren, box, SDL_Color{18, 48, 36, 245}, c_green);
            draw_txt_wrapped(ren, fs.body, tr.done_desc, 100, 210, 620, 26, c_white, true);
            fill_card(ren, btn_main, in_rect(mx, my, btn_main) ? c_green : SDL_Color{46, 168, 98, 255}, c_white);
            draw_txt(ren, fs.body, tr.btn_finish, 410, 460, c_white, true, true);
        }

        SDL_RenderPresent(ren);
    }

    quit_worker.store(true);
    if (worker.joinable()) worker.join();
    TTF_Quit(); SDL_Quit();
    return 0;
}
