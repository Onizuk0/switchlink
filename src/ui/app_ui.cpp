#include "ui/app_ui.hpp"
#include <mbedtls/platform_util.h>
#include "ui/theme.hpp"
#include "core/shortcut_options.hpp"
#include "ui/settings_layout.hpp"
#include "core/cover_loader.hpp"
#include "core/platform.hpp"
#include "core/shortcut_installer.hpp"

#include <algorithm>
#include <csetjmp>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iomanip>
#include <jpeglib.h>
#include <pthread.h>
#include <sstream>
#include <utility>
#include <vector>

namespace switchlink {
using namespace theme;

namespace {
constexpr int kLogicalW = 1280;
constexpr int kLogicalH = 720;
constexpr double kRefreshMs = 1000.0 / 60.0;

double elapsed_ms(uint64_t from, uint64_t to) {
    return armTicksToNs(to - from) / 1000000.0;
}

constexpr const char* kSwitchFaceLabelMapping =
    "000038f853776974636820436f6e7400,Switch Controller,"
    "a:b0,b:b1,back:b11,dpdown:b15,dpleft:b12,dpright:b14,dpup:b13,"
    "leftshoulder:b6,leftstick:b4,lefttrigger:b8,leftx:a0,lefty:a1,"
    "rightshoulder:b7,rightstick:b5,righttrigger:b9,rightx:a2,righty:a3,"
    "start:b10,x:b2,y:b3,";

constexpr char kRepository[] = "https://github.com/Onizuk0/switchlink";
constexpr SDL_Rect kRepositoryButton{268, 170, 744, 50};
constexpr SDL_Rect kBridgePrevious{85, 217, 84, 94};
constexpr SDL_Rect kBridgeNext{511, 217, 84, 94};
constexpr SDL_Rect kPromptCancel{270, 439, 350, 64};
constexpr SDL_Rect kPromptConfirm{660, 439, 350, 64};

bool point_in_rect(int x, int y, const SDL_Rect& r) {
    return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h;
}

const char* flag_code_for_lang(int index) {
    static const char* const kFlags[I18n::kLangCount] = {
        "gb", "ru", "es", "de", "pt", "cn", "jp", "kr"
    };
    return (index >= 0 && index < I18n::kLangCount) ? kFlags[index] : "gb";
}

struct CachedTextEntry {
    DekoRenderer* owner = nullptr;
    TTF_Font* font = nullptr;
    std::string text;
    SDL_Color color{};
    DekoTexture* tex = nullptr;
    int w = 0;
    int h = 0;
    uint64_t last_use = 0;
    uint64_t last_frame = 0;
};

constexpr size_t kMaxTextCacheEntries = 192;
std::vector<CachedTextEntry> g_text_cache;
uint64_t g_text_cache_tick = 0;
uint64_t g_text_frame_id = 1;

void clear_text_cache_for(DekoRenderer* owner) {
    for (auto it = g_text_cache.begin(); it != g_text_cache.end();) {
        if (!owner || it->owner == owner) {
            if (it->tex && it->owner) it->owner->destroy_texture(it->tex);
            it = g_text_cache.erase(it);
        } else {
            ++it;
        }
    }
}

struct UiJpegErr {
    jpeg_error_mgr pub;
    jmp_buf env;
};

void ui_jpeg_error_exit(j_common_ptr cinfo) {
    longjmp(reinterpret_cast<UiJpegErr*>(cinfo->err)->env, 1);
}

DekoTexture* load_jpeg_file_to_tex(DekoRenderer& deko, const char* path) {
    FILE* f = std::fopen(path, "rb");
    if (!f) return nullptr;
    jpeg_decompress_struct cinfo{};
    UiJpegErr jerr{};
    cinfo.err = jpeg_std_error(&jerr.pub);
    jerr.pub.error_exit = ui_jpeg_error_exit;
    if (setjmp(jerr.env)) {
        jpeg_destroy_decompress(&cinfo);
        std::fclose(f);
        return nullptr;
    }
    jpeg_create_decompress(&cinfo);
    jpeg_stdio_src(&cinfo, f);
    if (jpeg_read_header(&cinfo, TRUE) != JPEG_HEADER_OK ||
        cinfo.image_width == 0 || cinfo.image_height == 0 ||
        cinfo.image_width > 4096 || cinfo.image_height > 4096) {
        jpeg_destroy_decompress(&cinfo);
        std::fclose(f);
        return nullptr;
    }
    cinfo.out_color_space = JCS_RGB;
    jpeg_start_decompress(&cinfo);
    if (cinfo.output_width == 0 || cinfo.output_height == 0 ||
        cinfo.output_width > 4096 || cinfo.output_height > 4096) {
        jpeg_destroy_decompress(&cinfo);
        std::fclose(f);
        return nullptr;
    }
    const int w = static_cast<int>(cinfo.output_width);
    const int h = static_cast<int>(cinfo.output_height);
    std::vector<uint8_t> rgb(static_cast<size_t>(w) * 3u);
    std::vector<uint8_t> rgba(static_cast<size_t>(w) * static_cast<size_t>(h) * 4u);
    while (cinfo.output_scanline < cinfo.output_height) {
        const int y = static_cast<int>(cinfo.output_scanline);
        JSAMPROW row = rgb.data();
        jpeg_read_scanlines(&cinfo, &row, 1);
        uint8_t* dst = rgba.data() + static_cast<size_t>(y) * static_cast<size_t>(w) * 4u;
        for (int x = 0; x < w; ++x) {
            dst[x * 4 + 0] = rgb[x * 3 + 0];
            dst[x * 4 + 1] = rgb[x * 3 + 1];
            dst[x * 4 + 2] = rgb[x * 3 + 2];
            dst[x * 4 + 3] = 255;
        }
    }
    jpeg_finish_decompress(&cinfo);
    jpeg_destroy_decompress(&cinfo);
    std::fclose(f);
    return deko.create_rgba_texture(rgba.data(), w, h, w * 4);
}

DekoTexture* load_rgba_file_to_tex(DekoRenderer& deko, const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return nullptr;
    uint32_t dims[2]{};
    if (std::fread(dims, sizeof(uint32_t), 2, f) != 2 || dims[0] == 0 || dims[1] == 0 || dims[0] > 1024 || dims[1] > 1024) {
        std::fclose(f);
        return nullptr;
    }
    const size_t nbytes = static_cast<size_t>(dims[0]) * static_cast<size_t>(dims[1]) * 4u;
    std::vector<uint8_t> buf(nbytes);
    if (std::fread(buf.data(), 1, nbytes, f) != nbytes) {
        std::fclose(f);
        return nullptr;
    }
    std::fclose(f);
    return deko.create_rgba_texture(buf.data(), static_cast<int>(dims[0]), static_cast<int>(dims[1]), static_cast<int>(dims[0] * 4u));
}

} // namespace

AppUI::AppUI(AppConfig& config, Logger& logger, TelemetryStore& telemetry, I18n& i18n)
    : config_(config), logger_(logger), telemetry_(telemetry), i18n_(i18n) {
    screen_ = config_.first_run ? UiScreen::FirstRunLanguage : UiScreen::MainMenu;
    was_docked_ = AppConfig::is_docked_now();
}

AppUI::~AppUI() {
    shutdown();
}

bool AppUI::init() {
    cover_cancelled_.store(false);
    if (SDL_Init(SDL_INIT_GAMECONTROLLER | SDL_INIT_AUDIO) != 0) {
        logger_.error(std::string("SDL_Init failed: ") + SDL_GetError());
        return false;
    }

    hidInitializeTouchScreen();
    const AppletType atype = appletGetAppletType();
    is_applet_mode_ = (atype != AppletType_Application && atype != AppletType_SystemApplication);
    show_applet_popup_ = is_applet_mode_;

    SDL_GameControllerAddMapping(kSwitchFaceLabelMapping);

    if (!deko_.init(logger_)) {
        logger_.error("Failed to initialize DekoRenderer");
        return false;
    }
    if (TTF_Init() != 0) return false;

    const int joy_count = SDL_NumJoysticks();
    for (int i = 0; i < joy_count; ++i) {
        if (SDL_IsGameController(i)) {
            controller_ = SDL_GameControllerOpen(i);
            if (controller_) break;
        }
    }

    if (!load_fonts()) return false;
    load_romfs_assets();
    Platform::close_romfs();
    init_particles();
    sounds_.set_volume(config_.ui_sound_volume);
    sounds_.init();
    sounds_.play(show_applet_popup_ ? UiSfx::Warn : UiSfx::Boot);

    fade_alpha_ = 1.0f;
    fade_dir_ = -1;
    last_frame_ms_ = SDL_GetTicks64();
    return true;
}

bool AppUI::launch_home_game() {
    const auto id = ShortcutInstaller::running_id();
    if (!GameShortcut::valid_id(id)) return false;
    const auto* entry = config_.shortcut_by_id(id);
    if (!entry || !config_.select_shortcut_host(*entry)) {
        logger_.warn("HOME launch: missing shortcut or paired PC");
        show_toast("shortcut_no_host", 3200, true);
        return false;
    }
    // Bypass the PC picker, tutorial and fades. Discovery is pinned to the saved client ID.
    pending_stream_game_id_ = entry->game.game_id;
    logger_.info("HOME launch: gameId=" + std::to_string(pending_stream_game_id_) +
                 " iconSource=" + (entry->icon_size ? std::to_string(entry->icon_size) : "SwitchLink"));
    sounds_.suspend();
    screen_ = UiScreen::Streaming;
    if (on_connect_) on_connect_(pending_stream_game_id_, false);
    if (entry->can_upgrade()) shortcuts_.tick(config_, logger_, true);
    return true;
}

void AppUI::load_romfs_assets() {
    shortcuts_.init(config_, ShortcutInstaller::running_id());
    bg_tex_ = load_jpeg_file_to_tex(deko_, "romfs:/bg.jpg");
    const char* cats[] = {"buttons", "flags", "icons", "qr"};
    for (const char* cat : cats) {
        std::error_code ec;
        const std::string dir = std::string("romfs:/") + cat;
        if (!std::filesystem::exists(dir, ec)) continue;
        for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
            if (entry.path().extension() == ".rgba") {
                const std::string key = std::string(cat) + "/" + entry.path().stem().string();
                DekoTexture* t = load_rgba_file_to_tex(deko_, entry.path().string());
                if (t) romfs_icons_[key] = t;
            }
        }
    }
}

void AppUI::free_romfs_assets() {
    if (bg_tex_) { deko_.destroy_texture(bg_tex_); bg_tex_ = nullptr; }
    for (auto& kv : romfs_icons_) {
        if (kv.second) deko_.destroy_texture(kv.second);
    }
    romfs_icons_.clear();
}

void AppUI::init_particles() {
    particles_.clear();
    particles_.reserve(36);
    uint32_t seed = 0x53574C4Bu;
    auto rnd = [&]() -> float {
        seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
        return static_cast<float>(seed & 0xFFFFu) / 65535.0f;
    };
    for (int i = 0; i < 36; ++i) {
        Particle p{};
        p.x = rnd() * 1280.0f;
        p.y = rnd() * 720.0f;
        p.vx = (rnd() - 0.5f) * 26.0f;
        p.vy = -8.0f - rnd() * 20.0f;
        p.size = 2.0f + rnd() * 4.5f;
        const bool purple = (p.x > 740.0f) || (rnd() > 0.65f);
        p.r = purple ? 165 : 70;
        p.g = purple ? 95  : 195;
        p.b = 255;
        p.a = static_cast<uint8_t>(28 + rnd() * 64.0f);
        particles_.push_back(p);
    }
}

void AppUI::update_and_draw_background(float dt) {
    if (bg_tex_) {
        deko_.draw_texture(bg_tex_, 0.0f, 0.0f, 1280.0f, 720.0f, 255);
    }
    for (auto& p : particles_) {
        p.x += p.vx * dt;
        p.y += p.vy * dt;
        p.vx += std::sin(p.y * 0.018f) * 4.0f * dt;
        if (p.y < -10.0f) { p.y = 730.0f; }
        if (p.x < -10.0f) { p.x = 1290.0f; }
        if (p.x > 1290.0f) { p.x = -10.0f; }
        deko_.draw_rect(p.x - p.size, p.y - p.size, p.size * 2.2f, p.size * 2.2f, p.r, p.g, p.b, p.a / 3);
        deko_.draw_rect(p.x, p.y, p.size, p.size, p.r, p.g, p.b, p.a);
    }
}

void AppUI::start_fade_out_then(std::function<void()> action) {
    fade_dir_ = 1;
    pending_fade_action_ = std::move(action);
}

void AppUI::trigger_home_shortcut_install() {
    std::string detail;
    const ShortcutResult res = ShortcutInstaller::install(detail);
    const bool added = res == ShortcutResult::Added;
    const bool exists = res == ShortcutResult::AlreadyExists;
    sounds_.play(added || exists ? UiSfx::Notify : UiSfx::Error);
    show_toast(added ? "shortcut_added" : exists ? "shortcut_exists" : "shortcut_failed", 3800, true);
}

SDL_JoystickID AppUI::controller_instance_id() const {
    if (!controller_) return -1;
    SDL_Joystick* joy = SDL_GameControllerGetJoystick(controller_);
    return joy ? SDL_JoystickInstanceID(joy) : -1;
}

void AppUI::clear_video_frame(bool report_pending) {
    presentation_window_ms_ = 0;
    presentation_count_ = 0;
    presentation_fps_ = 0.0;
    render_start_tick_ = last_decoded_tick_ = last_latency_log_ms_ = 0;
    render_cpu_ms_ = decoded_interval_ms_ = 0.0;
    latency_samples_ = 0;
    queue_p95_ms_ = submit_p95_ms_ = -1.0;
    if (report_pending && on_frame_result_) {
        if (current_frame_pending_) on_frame_result_(current_video_frame_.steam_frame_id, false);
        if (side_frame_pending_) on_frame_result_(side_video_frame_.steam_frame_id, false);
    }
    current_frame_pending_ = false;
    side_frame_pending_ = false;
    current_frame_submitted_ = false;
    side_frame_submitted_ = false;
    has_video_frame_ = false;
    has_side_frame_ = false;
    deko_.clear_video_cache();
    current_video_frame_.release_hw_frame();
    side_video_frame_.release_hw_frame();
}

void AppUI::clear_cover_cache() {
    for (auto& kv : cover_textures_) {
        if (kv.second) deko_.destroy_texture(kv.second);
    }
    cover_textures_.clear();
}

void AppUI::shutdown() {
    editor_.shutdown();
    shortcuts_.stop(config_, logger_);
    updater_.stop();
    cover_cancelled_.store(true);
    if (cover_thread_joinable_) {
        pthread_join(cover_thread_, nullptr);
        cover_thread_joinable_ = false;
    }
    clear_video_frame();
    clear_cover_cache();
    free_romfs_assets();
    clear_text_cache_for(&deko_);
    sounds_.shutdown();
    deko_.shutdown();
    for (auto& fg : font_groups_) {
        if (fg.title) { TTF_CloseFont(fg.title); fg.title = nullptr; }
        if (fg.body)  { TTF_CloseFont(fg.body);  fg.body = nullptr; }
        if (fg.small) { TTF_CloseFont(fg.small); fg.small = nullptr; }
    }
    if (controller_) { SDL_GameControllerClose(controller_); controller_ = nullptr; }
    TTF_Quit();
    SDL_Quit();
}

bool AppUI::load_fonts() {
    const PlSharedFontType types[3] = {
        PlSharedFontType_Standard,
        PlSharedFontType_ChineseSimplified,
        PlSharedFontType_KO
    };
    PlFontData std_data{};
    if (R_FAILED(plGetSharedFontByType(&std_data, PlSharedFontType_Standard))) return false;
    for (int i = 0; i < 3; ++i) {
        PlFontData fd{};
        if (R_FAILED(plGetSharedFontByType(&fd, types[i])) || !fd.address || fd.size == 0) fd = std_data;
        auto open_mem = [&](int pt) -> TTF_Font* {
            SDL_RWops* rw = SDL_RWFromConstMem(fd.address, static_cast<int>(fd.size));
            return rw ? TTF_OpenFontRW(rw, 1, pt) : nullptr;
        };
        font_groups_[i].title = open_mem(38);
        font_groups_[i].body  = open_mem(22);
        font_groups_[i].small = open_mem(17);
        if (!font_groups_[i].title || !font_groups_[i].body || !font_groups_[i].small) return false;
    }
    return true;
}

const AppUI::FontGroup& AppUI::active_fonts() const {
    const int idx = static_cast<int>(i18n_.active_font_script());
    return font_groups_[(idx >= 0 && idx < 3) ? idx : 0];
}

const AppUI::FontGroup& AppUI::fonts_for_lang(int lang_idx) const {
    const int idx = static_cast<int>(I18n::font_script_for_language(lang_idx));
    return font_groups_[(idx >= 0 && idx < 3) ? idx : 0];
}

DekoTexture* AppUI::get_or_load_cover(uint64_t game_id) {
    if (game_id == 0) return nullptr;
    auto it = cover_textures_.find(game_id);
    if (it != cover_textures_.end()) return it->second;

    DecodedCoverRGBA ready_dec;
    bool has_ready = false;
    {
        std::lock_guard<std::mutex> lock(cover_mutex_);
        if (cover_failed_.count(game_id)) return nullptr;
        auto dit = cover_decoded_ready_.find(game_id);
        if (dit != cover_decoded_ready_.end()) {
            ready_dec = std::move(dit->second);
            cover_decoded_ready_.erase(dit);
            has_ready = true;
        }
    }
    if (has_ready) {
        if (!ready_dec.pixels.empty()) {
            DekoTexture* tex = deko_.create_rgba_texture(ready_dec.pixels.data(), ready_dec.width, ready_dec.height, ready_dec.width * 4);
            if (tex) { cover_textures_[game_id] = tex; return tex; }
        }
        std::lock_guard<std::mutex> lock(cover_mutex_);
        cover_failed_.insert(game_id);
        return nullptr;
    }
    {
        std::lock_guard<std::mutex> lock(cover_mutex_);
        if (cover_fetching_.empty()) {
            if (cover_thread_joinable_) {
                pthread_join(cover_thread_, nullptr);
                cover_thread_joinable_ = false;
            }
            cover_fetching_.insert(game_id);
            struct FetchCtx { AppUI* self; uint64_t gid; };
            auto* fctx = new FetchCtx{this, game_id};
            pthread_attr_t attr{};
            pthread_attr_init(&attr);
            pthread_attr_setstacksize(&attr, 256 * 1024);
            if (pthread_create(&cover_thread_, &attr, [](void* arg) -> void* {
                    auto* c = static_cast<FetchCtx*>(arg);
                    DecodedCoverRGBA dec;
                    const bool ok = CoverLoader::ensure_cover_cached(c->gid, c->self->cover_cancelled_) &&
                                    !c->self->cover_cancelled_.load() &&
                                    CoverLoader::load_and_decode_cover(c->gid, dec);
                    {
                        std::lock_guard<std::mutex> l(c->self->cover_mutex_);
                        if (ok) c->self->cover_decoded_ready_[c->gid] = std::move(dec);
                        else c->self->cover_failed_.insert(c->gid);
                        c->self->cover_fetching_.erase(c->gid);
                    }
                    delete c;
                    return nullptr;
                }, fctx) != 0) {
                cover_fetching_.erase(game_id);
                cover_failed_.insert(game_id);
                delete fctx;
            } else {
                cover_thread_joinable_ = true;
            }
            pthread_attr_destroy(&attr);
        }
    }
    return nullptr;
}

int AppUI::main_host_tile_count() const {
    return config_.saved_hosts.empty() ? 1 : static_cast<int>(config_.saved_hosts.size());
}

int AppUI::main_tile_count() const {
    if (main_tab_ == 0) {
        if (config_.saved_hosts.empty()) return 1;
        return static_cast<int>(config_.saved_hosts.size() + config_.recent_games_for_selected().size());
    }
    return 1 + static_cast<int>(config_.saved_hosts.size());
}

namespace {
constexpr int kCaptionInset = 78;
constexpr int cover_pad(bool focused) { return focused ? 6 : 4; }

constexpr int game_tile_width(int height, bool focused) {
    const int pad = cover_pad(focused);
    const int image_h = height - kCaptionInset - pad;
    return 2 * pad + (image_h * CoverLoader::capsule_width + CoverLoader::capsule_height / 2)
                     / CoverLoader::capsule_height;
}
} // namespace

SDL_Rect AppUI::main_tile_rect(int index, bool focused) const {
    constexpr int side = 384;
    constexpr int gap = 28;
    constexpr int game_width = game_tile_width(side, true);
    const int hosts = main_tab_ == 0 ? main_host_tile_count() : main_tile_count();
    const int games_before = std::max(0, index - hosts);
    const int left = 76 + index * (side + gap) + games_before * (game_width - side);
    const bool game = index >= hosts;
    const int slot = game ? game_width : side;
    const int h = focused ? side : 356;
    const int w = game ? game_tile_width(h, focused) : h;
    return {left + (slot - w) / 2, 166 + (side - h) / 2, w, h};
}

void AppUI::center_main_tile() {
    const auto tile = main_tile_rect(tile_focus_, true);
    tile_scroll_target_ = std::max(0.0f, tile.x + (tile.w - kLogicalW) * 0.5f);
}

void AppUI::launch_stream_with_tutorial_check(uint64_t game_id, bool bridge_lan_test) {
    pending_bridge_lan_test_ = bridge_lan_test;
    pending_stream_game_id_ = game_id;
    if (!config_.hotkeys_tutorial_shown) {
        config_.hotkeys_tutorial_shown = true;
        config_.save(Platform::config_path());
        show_hotkeys_popup_ = true;
        sounds_.play(UiSfx::Warn);
        return;
    }
    sounds_.play(UiSfx::Connect);
    start_fade_out_then([this, game_id, bridge_lan_test]() {
        config_.save(Platform::config_path());
        clear_video_frame();
        sounds_.suspend();
        screen_ = UiScreen::Streaming;
        if (on_connect_) on_connect_(game_id, bridge_lan_test);
    });
}

void AppUI::begin_connect_to_host(const std::string& ip, uint64_t game_id, bool check_first_time_offer) {
    if (!ip.empty()) {
        config_.selected_host_ip = ip;
        config_.last_host_ip = ip;
    }
    const bool first_time_for_pc = config_.mark_host_connected_once(config_.selected_host_ip, config_.selected_host_id);
    config_.save(Platform::config_path());
    if (check_first_time_offer && first_time_for_pc && game_id == 0) {
        net_offer_focus_ = 0;
        sounds_.play(UiSfx::Warn);
        screen_ = UiScreen::FirstRunNetOffer;
        return;
    }
    launch_stream_with_tutorial_check(game_id);
}

void AppUI::show_toast(const char* key, uint64_t duration, bool bottom) {
    toast_bottom_ = bottom;
    toast_text_ = i18n_.tr(key);
    toast_until_ms_ = SDL_GetTicks64() + duration;
}

void AppUI::open_settings(SettingsTab tab, int focus) {
    if (tab == SettingsTab::Language) language_before_picker_ = config_.language_index;
    if (settings::bridge_page(tab)) bridge_host_id_ = config_.selected_host_id;
    settings_tab_ = tab;
    settings_focus_ = focus;
    settings_entrance_ = 0;
    settings_lift_.fill(0.f);
    screen_ = UiScreen::Settings;
    log_clear_status_ = i18n_.tr("val_press_a");
}

const GameShortcut* AppUI::settings_shortcut() const {
    auto host = settings_game_.host_client_id;
    if (!host && config_.selected_host()) host = config_.selected_host()->client_id;
    return config_.shortcut_for(host, settings_game_.game_id);
}

void AppUI::select_settings_tile() {
    const auto tiles = settings::tiles(settings_tab_);
    if (static_cast<size_t>(settings_focus_) >= tiles.size()) return;
    const auto action = tiles[settings_focus_].action;
    switch (action) {
        case SettingsTab::Handheld:
            open_settings(AppConfig::is_docked_now() ? SettingsTab::Docked : SettingsTab::Handheld);
            break;
        case SettingsTab::AddApplication: trigger_home_shortcut_install(); break;
        case SettingsTab::AddGame: {
            auto game = settings_game_;
            game.title = shortcut::default_title(game);
            GameShortcuts::Request request{std::move(game)};
            if (const auto* saved = settings_shortcut()) request.show_badge = saved->show_badge;
            show_toast(shortcuts_.request(config_, std::move(request)), 3200, true);
            break;
        }
        case SettingsTab::RemoveRecent:
            config_.remove_recent(settings_game_);
            tile_focus_ = std::min(tile_focus_, main_tile_count() - 1);
            center_main_tile();
            handle_action_back();
            show_toast("recent_removed");
            break;
        default: open_settings(action); break;
    }
}

int AppUI::current_tab_row_count() const {
    switch (settings_tab_) {
        case SettingsTab::Handheld:
        case SettingsTab::Docked:
        case SettingsTab::Controls: return 7;
        case SettingsTab::Network: return settings::kBridgeRow + 1;
        case SettingsTab::Bridge: return bridge_selection().host ? 3 : 1;
        case SettingsTab::Volume: return 2;
        default: return 1;
    }
}

void AppUI::switch_settings_tab(int delta) {
    if (settings::bridge_page(settings_tab_)) {
        cycle_bridge_host(delta);
        return;
    }
    if (settings_tab_ == SettingsTab::Volume) {
        adjust_setting(settings_focus_, delta * 5);
        return;
    }
    if (!settings::quality(settings_tab_)) return;
    settings_tab_ = settings_tab_ == SettingsTab::Docked ? SettingsTab::Handheld : SettingsTab::Docked;
    settings_entrance_ = 0;
    sounds_.play(UiSfx::Notify);
}

void AppUI::apply_net_test_recommendations() {
    const NetTestStats nt = telemetry_.net_test_snapshot();
    if (!nt.finished) return;
    config_.handheld.apply_preset(nt.rec_handheld_preset, false);
    config_.handheld.resolution = nt.rec_handheld_res;
    config_.handheld.fps = nt.rec_handheld_fps;
    config_.handheld.bitrate_kbps = std::min(50000, nt.rec_handheld_bitrate_kbps);
    config_.docked.apply_preset(nt.rec_docked_preset, true);
    config_.docked.resolution = nt.rec_docked_res;
    config_.docked.fps = nt.rec_docked_fps;
    config_.docked.bitrate_kbps = std::min(50000, nt.rec_docked_bitrate_kbps);
    config_.clamp();
    config_.save(Platform::config_path());
}

void AppUI::upload_video_frame(DecodedFrameNV12& frame) {
    if (frame.width <= 0 || frame.height <= 0) return;
    if (frame.decoded_tick > last_decoded_tick_) {
        if (last_decoded_tick_ != 0) {
            const double sample_ms = elapsed_ms(last_decoded_tick_, frame.decoded_tick);
            if (sample_ms >= 4.0 && sample_ms <= 100.0) {
                decoded_interval_ms_ = decoded_interval_ms_ > 0.0
                    ? 0.8 * decoded_interval_ms_ + 0.2 * sample_ms : sample_ms;
            } else if (sample_ms > 100.0) {
                decoded_interval_ms_ = 0.0;
            }
        }
        last_decoded_tick_ = frame.decoded_tick;
    }
    if (frame.width < frame.height) {
        if (side_frame_pending_ && on_frame_result_) on_frame_result_(side_video_frame_.steam_frame_id, false);
        side_frame_pending_ = true;
        side_video_frame_.swap(frame);
        has_side_frame_ = (side_video_frame_.hw_frame != nullptr);
    } else {
        if (current_frame_pending_ && on_frame_result_) on_frame_result_(current_video_frame_.steam_frame_id, false);
        current_frame_pending_ = true;
        current_video_frame_.swap(frame);
        has_video_frame_ = (current_video_frame_.hw_frame != nullptr);
        if (side_frame_pending_ && on_frame_result_) on_frame_result_(side_video_frame_.steam_frame_id, false);
        side_frame_pending_ = false;
        if (has_side_frame_) {
            has_side_frame_ = false;
            side_video_frame_.release_hw_frame();
        }
    }
}

bool AppUI::poll_and_render() {
    if (!appletMainLoop()) return false;
    if (bridge_notice_) {
        if (const char* message = bridge_notice_()) {
            if (pairing_host_id_ && screen_ == UiScreen::Settings &&
                settings::bridge_page(settings_tab_) && telemetry_.routes.get(pairing_host_id_).linked) {
                open_settings(SettingsTab::Bridge);
                bridge_host_id_ = pairing_host_id_;
            }
            pairing_host_id_ = 0;
            show_toast(message, 3800, true);
        }
    }

    const uint64_t now_ms = SDL_GetTicks64();
    const float dt = std::clamp(static_cast<float>(now_ms - last_frame_ms_) / 1000.0f, 0.001f, 0.1f);
    last_frame_ms_ = now_ms;

    const float move = 1.0f - std::exp(-16.f * dt);
    main_tab_pos_ += (main_tab_ - main_tab_pos_) * move;
    if (screen_ == UiScreen::Settings) {
        settings_entrance_ += (1.f - settings_entrance_) * move;
        for (int i = 0; i < 6; ++i)
            settings_lift_[i] += ((settings_focus_ == i ? 1.f : 0.f) - settings_lift_[i]) * move;
    }
    editor_.tick();
    if (const char* notice = shortcuts_.tick(config_, logger_, screen_ == UiScreen::MainMenu && !fade_dir_))
        show_toast(notice, 3200, true);

    // Dock / Handheld transition sound (paid)
    const bool docked_now = AppConfig::is_docked_now();
    if (docked_now != was_docked_) {
        was_docked_ = docked_now;
        sounds_.play(UiSfx::ModeChange);
    }

    if (on_reconnect_started_ && on_reconnect_started_() && screen_ == UiScreen::Streaming) {
        side_menu_open_ = false;
        prev_stream_touch_ = HidTouchScreenState{};
        clear_video_frame(false);
    }

    // Return to the main menu after the host disconnects for good.
    if (on_check_host_disc_ && on_check_host_disc_()) {
        if (screen_ == UiScreen::Streaming) {
            side_menu_open_ = false;
            prev_stream_touch_ = HidTouchScreenState{};
            clear_video_frame();
            if (on_disconnect_) on_disconnect_();
            shortcuts_.after_stream(config_);
            sounds_.resume();
            if (on_check_desktop_fail_ && on_check_desktop_fail_()) {
                show_desktop_fail_popup_ = true;
                sounds_.play(UiSfx::Error);
            } else {
                sounds_.play(UiSfx::Back);
            }
            screen_ = UiScreen::MainMenu;
            fade_alpha_ = 1.0f;
            fade_dir_ = -1;
            if (on_resume_discovery_) on_resume_discovery_();
        }
    }

    if (fade_dir_ == 0 && (screen_ == UiScreen::Streaming || screen_ == UiScreen::NetworkTest) &&
        on_take_pin_prompt_) {
        bool pin_rejected = false;
        std::string pin_host;
        if (on_take_pin_prompt_(pin_rejected, pin_host)) {
            prompt_host_stream_pin(pin_rejected, pin_host);
        }
    }

    // Smooth darkness fade-in / fade-out
    if (fade_dir_ < 0) {
        fade_alpha_ = std::max(0.0f, fade_alpha_ - dt * 1.85f);
        if (fade_alpha_ <= 0.0f) fade_dir_ = 0;
    } else if (fade_dir_ > 0) {
        fade_alpha_ = std::min(1.0f, fade_alpha_ + dt * 2.4f);
        if (fade_alpha_ >= 1.0f) {
            fade_dir_ = -1;
            if (pending_fade_action_) {
                auto act = std::move(pending_fade_action_);
                pending_fade_action_ = nullptr;
                act();
            }
        }
    }

    // Smooth tile carousel scroll
    tile_scroll_ += (tile_scroll_target_ - tile_scroll_) * move;

    const bool in_focus = (appletGetFocusState() == AppletFocusState_InFocus);
    if (was_in_focus_ && !in_focus) {
        if (on_focus_lost_) on_focus_lost_();
        if (screen_ == UiScreen::Streaming && on_touch_) {
            for (s32 i = 0; i < prev_stream_touch_.count; ++i) {
                on_touch_(2, prev_stream_touch_.touches[i].finger_id,
                          prev_stream_touch_.touches[i].x / 1280.0f,
                          prev_stream_touch_.touches[i].y / 720.0f);
            }
        }
        prev_stream_touch_ = HidTouchScreenState{};
    }
    if (!was_in_focus_ && in_focus && screen_ == UiScreen::Streaming && on_focus_gained_) on_focus_gained_();
    was_in_focus_ = in_focus;

    HidTouchScreenState touch{};
    if (in_focus && hidGetTouchScreenStates(&touch, 1) > 0) {
        const bool down = (touch.count > 0);
        if (show_desktop_fail_popup_) {
            if (down && !touch_was_down_) {
                show_desktop_fail_popup_ = false;
                sounds_.play(UiSfx::Confirm);
            }
        } else if (show_applet_popup_) {
            if (down && !touch_was_down_) {
                show_applet_popup_ = false;
                sounds_.play(UiSfx::Confirm);
            }
        } else if (show_hotkeys_popup_) {
            if (down && !touch_was_down_) {
                show_hotkeys_popup_ = false;
                launch_stream_with_tutorial_check(pending_stream_game_id_, pending_bridge_lan_test_);
            }
        } else if (screen_ != UiScreen::Streaming) {
            if (down && !touch_was_down_) {
                handle_click_at(static_cast<int>(touch.touches[0].x),
                                static_cast<int>(touch.touches[0].y));
            }
        } else if (side_menu_open_) {
            if (down && !touch_was_down_) {
                const int tx = static_cast<int>(touch.touches[0].x);
                const int ty = static_cast<int>(touch.touches[0].y);
                if (tx < 840) {
                    side_menu_open_ = false;
                    config_.save(Platform::config_path());
                } else {
                    for (int i = 0; i < 8; ++i) {
                        SDL_Rect r{864, 92 + i * 68, 392, 58};
                        if (point_in_rect(tx, ty, r)) {
                            side_menu_focus_ = i;
                            handle_side_menu_action(SDL_CONTROLLER_BUTTON_A);
                            break;
                        }
                    }
                }
            }
        } else if (config_.touch_input_enabled && on_touch_) {
            if (touch.count > 16) touch.count = 16;
            for (s32 i = 0; i < prev_stream_touch_.count; ++i) {
                bool found = false;
                for (s32 j = 0; j < touch.count; ++j)
                    if (touch.touches[j].finger_id == prev_stream_touch_.touches[i].finger_id) { found = true; break; }
                if (!found)
                    on_touch_(2, prev_stream_touch_.touches[i].finger_id,
                              prev_stream_touch_.touches[i].x / 1280.0f,
                              prev_stream_touch_.touches[i].y / 720.0f);
            }
            for (s32 i = 0; i < touch.count; ++i) {
                s32 prev_idx = -1;
                for (s32 j = 0; j < prev_stream_touch_.count; ++j)
                    if (prev_stream_touch_.touches[j].finger_id == touch.touches[i].finger_id) { prev_idx = j; break; }
                if (prev_idx < 0)
                    on_touch_(0, touch.touches[i].finger_id, touch.touches[i].x / 1280.0f, touch.touches[i].y / 720.0f);
                else if (touch.touches[i].x != prev_stream_touch_.touches[prev_idx].x ||
                         touch.touches[i].y != prev_stream_touch_.touches[prev_idx].y)
                    on_touch_(1, touch.touches[i].finger_id, touch.touches[i].x / 1280.0f, touch.touches[i].y / 720.0f);
            }
            prev_stream_touch_ = touch;
        }
        touch_was_down_ = down;
    }

    // Keep focus on the preview while the user moves the left stick.
    const bool preview_left = screen_ == UiScreen::Settings && settings_tab_ == SettingsTab::Controls &&
                              settings_focus_ == 5;
    if (in_focus && !preview_left && controller_ && prompt_ == Prompt::None &&
        host_to_forget_.ip.empty() && !show_desktop_fail_popup_ && !show_applet_popup_ && !show_hotkeys_popup_ && (screen_ != UiScreen::Streaming || side_menu_open_)) {
        const int ax = SDL_GameControllerGetAxis(controller_, SDL_CONTROLLER_AXIS_LEFTX);
        const int ay = SDL_GameControllerGetAxis(controller_, SDL_CONTROLLER_AXIS_LEFTY);
        int nx = stick_dir_x_, ny = stick_dir_y_;
        if (std::abs(ax) < 11000) nx = 0;
        if (std::abs(ay) < 11000) ny = 0;
        if (std::abs(ax) > 18000 || std::abs(ay) > 18000) {
            if (std::abs(ax) >= std::abs(ay)) { nx = (ax > 0) ? 1 : -1; ny = 0; }
            else { ny = (ay > 0) ? 1 : -1; nx = 0; }
        }
        const bool changed = (nx != stick_dir_x_ || ny != stick_dir_y_);
        stick_dir_x_ = nx; stick_dir_y_ = ny;
        if ((nx != 0 || ny != 0) && (changed || now_ms >= stick_next_ms_)) {
            stick_next_ms_ = now_ms + (changed ? 320 : 135);
            if (side_menu_open_) {
                if (ny < 0) handle_side_menu_action(SDL_CONTROLLER_BUTTON_DPAD_UP);
                else if (ny > 0) handle_side_menu_action(SDL_CONTROLLER_BUTTON_DPAD_DOWN);
                else if (nx < 0) handle_side_menu_action(SDL_CONTROLLER_BUTTON_DPAD_LEFT);
                else if (nx > 0) handle_side_menu_action(SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
            } else if (editor_.active()) {
                editor_.move(nx, ny);
            } else {
                if (ny < 0) handle_action_up();
                else if (ny > 0) handle_action_down();
                else if (nx < 0) handle_action_left();
                else if (nx > 0) handle_action_right();
            }
        }
    }

    // Bug 2 fix: check physical L+R via libnx pad OR SDL so hotkeys are never missed or leaked to Steam
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_QUIT) return false;
        if (ev.type == SDL_CONTROLLERDEVICEADDED && !controller_ && SDL_IsGameController(ev.cdevice.which)) {
            controller_ = SDL_GameControllerOpen(ev.cdevice.which);
        } else if (ev.type == SDL_CONTROLLERDEVICEREMOVED && controller_ && ev.cdevice.which == controller_instance_id()) {
            SDL_GameControllerClose(controller_);
            controller_ = nullptr;
        }

        const bool lr_held = controller_ &&
            SDL_GameControllerGetButton(controller_, SDL_CONTROLLER_BUTTON_LEFTSHOULDER) &&
            SDL_GameControllerGetButton(controller_, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);

        if (show_desktop_fail_popup_) {
            if (ev.type == SDL_CONTROLLERBUTTONDOWN &&
                (ev.cbutton.button == SDL_CONTROLLER_BUTTON_A || ev.cbutton.button == SDL_CONTROLLER_BUTTON_B)) {
                show_desktop_fail_popup_ = false;
                sounds_.play(UiSfx::Confirm);
            }
            continue;
        }
        if (show_applet_popup_) {
            if (ev.type == SDL_CONTROLLERBUTTONDOWN &&
                (ev.cbutton.button == SDL_CONTROLLER_BUTTON_A || ev.cbutton.button == SDL_CONTROLLER_BUTTON_B)) {
                show_applet_popup_ = false;
                sounds_.play(UiSfx::Confirm);
            }
            continue;
        }
        if (show_hotkeys_popup_) {
            if (ev.type == SDL_CONTROLLERBUTTONDOWN &&
                (ev.cbutton.button == SDL_CONTROLLER_BUTTON_A || ev.cbutton.button == SDL_CONTROLLER_BUTTON_B)) {
                show_hotkeys_popup_ = false;
                launch_stream_with_tutorial_check(pending_stream_game_id_, pending_bridge_lan_test_);
            }
            continue;
        }
        if (prompt_ != Prompt::None) {
            if (ev.type == SDL_CONTROLLERBUTTONDOWN) {
                if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_A) respond_to_prompt(true);
                if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_B) respond_to_prompt(false);
            }
            continue;
        }
        if (!host_to_forget_.ip.empty()) {
            if (ev.type == SDL_CONTROLLERBUTTONDOWN) {
                if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_A) confirm_forget_host();
                if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_B) {
                    host_to_forget_ = {};
                    sounds_.play(UiSfx::Back);
                }
            }
            continue;
        }

        if (screen_ == UiScreen::Streaming) {
            if (ev.type == SDL_CONTROLLERBUTTONDOWN) {
                if (lr_held && ev.cbutton.button == SDL_CONTROLLER_BUTTON_START) {
                    side_menu_open_ = !side_menu_open_;
                    sounds_.play(side_menu_open_ ? UiSfx::Notify : UiSfx::Back);
                    if (side_menu_open_) {
                        side_menu_focus_ = 0;
                        if (on_focus_lost_) on_focus_lost_();
                        prev_stream_touch_ = HidTouchScreenState{};
                    } else {
                        config_.save(Platform::config_path());
                    }
                    continue;
                }
                if (side_menu_open_) {
                    handle_side_menu_action(ev.cbutton.button);
                    continue;
                }
                if (lr_held && ev.cbutton.button == SDL_CONTROLLER_BUTTON_BACK) {
                    sounds_.play(UiSfx::Notify);
                    if (on_guide_pulse_) on_guide_pulse_();
                    continue;
                }
                if (!telemetry_.snapshot().streaming && ev.cbutton.button == SDL_CONTROLLER_BUTTON_B) {
                    handle_action_back();
                    continue;
                }
            }
            if (!side_menu_open_ && on_sdl_event_) {
                if (lr_held && (ev.type == SDL_CONTROLLERBUTTONDOWN || ev.type == SDL_CONTROLLERBUTTONUP) &&
                    (ev.cbutton.button == SDL_CONTROLLER_BUTTON_BACK || ev.cbutton.button == SDL_CONTROLLER_BUTTON_START)) {
                    continue;
                }
                on_sdl_event_(ev);
            }
            continue;
        }

        if (ev.type == SDL_CONTROLLERBUTTONDOWN) {
            if (editor_.active()) {
                editor_.button(ev.cbutton.button);
                continue;
            }
            switch (ev.cbutton.button) {
                case SDL_CONTROLLER_BUTTON_START:
                    if (screen_ == UiScreen::MainMenu) {
                        sounds_.play(UiSfx::Confirm);
                        open_settings(SettingsTab::Root);
                    } else if (screen_ == UiScreen::HostPicker) {
                        prompt_forget_host();
                    }
                    break;
                case SDL_CONTROLLER_BUTTON_BACK:
                    if (screen_ == UiScreen::MainMenu) {
                        trigger_home_shortcut_install();
                    }
                    break;
                case SDL_CONTROLLER_BUTTON_X:
                    if (screen_ == UiScreen::Settings && settings_tab_ == SettingsTab::Game) {
                        settings_focus_ = 1;
                        editor_.open();
                    } else if (screen_ == UiScreen::MainMenu) {
                        handle_main_secondary();
                    } else if (screen_ == UiScreen::HostPicker) {
                        sounds_.play(UiSfx::Confirm);
                        open_manual_ip_keyboard();
                    } else if (screen_ == UiScreen::NetworkTest && telemetry_.net_test_snapshot().finished) {
                        begin_connect_to_host(config_.selected_host_ip, 0, false);
                    }
                    break;
                case SDL_CONTROLLER_BUTTON_Y:
                    if (screen_ == UiScreen::Settings && settings::quality(settings_tab_) && game_profile_draft_.game_id) {
                        config_.remove_game_profile(game_profile_draft_.game_id);
                        game_profile_draft_ = {settings_game_.game_id, config_.handheld, config_.docked};
                        game_profile_dirty_ = false;
                        handle_action_back();
                    } else if ((screen_ == UiScreen::MainMenu || screen_ == UiScreen::HostPicker) && on_scan_hosts_) {
                        sounds_.play(UiSfx::Notify);
                        scan_hosts();
                    } else if (screen_ == UiScreen::NetworkTest) {
                        sounds_.play(UiSfx::Confirm);
                        net_rec_applied_ = false;
                        net_result_focus_ = 0;
                        if (on_net_test_) on_net_test_();
                    }
                    break;
                case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
                    if (screen_ == UiScreen::MainMenu) {
                        main_tab_ = (main_tab_ + 1) % 2;
                        tile_focus_ = 0;
                        tile_scroll_target_ = 0.0f;
                        sounds_.play(UiSfx::Notify);
                    } else if (screen_ == UiScreen::Settings) {
                        switch_settings_tab(-1);
                    }
                    break;
                case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
                    if (screen_ == UiScreen::MainMenu) {
                        main_tab_ = (main_tab_ + 1) % 2;
                        tile_focus_ = 0;
                        tile_scroll_target_ = 0.0f;
                        sounds_.play(UiSfx::Notify);
                    } else if (screen_ == UiScreen::Settings) {
                        switch_settings_tab(1);
                    }
                    break;
                case SDL_CONTROLLER_BUTTON_DPAD_UP:    handle_action_up(); break;
                case SDL_CONTROLLER_BUTTON_DPAD_DOWN:  handle_action_down(); break;
                case SDL_CONTROLLER_BUTTON_DPAD_LEFT:  handle_action_left(); break;
                case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: handle_action_right(); break;
                case SDL_CONTROLLER_BUTTON_A:          handle_action_confirm(); break;
                case SDL_CONTROLLER_BUTTON_B:          handle_action_back(); break;
                default: break;
            }
        }
    }

    const SDL_Color bg = (screen_ == UiScreen::Streaming && has_video_frame_)
                         ? SDL_Color{0, 0, 0, 255}
                         : kBgColor;
    bool keep_running = true;
    if (deko_.begin_frame(bg.r, bg.g, bg.b)) {
        ++g_text_frame_id;
        if (screen_ != UiScreen::Streaming) {
            update_and_draw_background(dt);
        }
        switch (screen_) {
            case UiScreen::FirstRunLanguage: render_first_run(); break;
            case UiScreen::FirstRunNetOffer: render_first_run_net_offer(); break;
            case UiScreen::MainMenu:         render_main_menu(); break;
            case UiScreen::HostPicker:       render_host_picker(); break;
            case UiScreen::Settings:         render_settings(); break;
            case UiScreen::NetworkTest:      render_network_test(); break;
            case UiScreen::Streaming:        keep_running = render_streaming(); break;
        }
        if (show_hotkeys_popup_) {
            render_hotkeys_tutorial_popup();
        }
        if (show_applet_popup_) {
            render_applet_warning_popup();
        }
        if (show_desktop_fail_popup_) {
            render_desktop_fail_popup();
        }
        if (!host_to_forget_.ip.empty()) render_forget_host_popup();
        // Arm the dialog only when it can actually be drawn. A pending check
        // must never turn an unrelated button press into download consent.
        if (updater_.status() == UpdateStatus::AwaitingConfirmation) {
            if (screen_ == UiScreen::Settings && settings_tab_ == SettingsTab::Update)
                prompt_ = Prompt::Update;
            else
                updater_.respond(logger_, false);
        }
        if (prompt_ != Prompt::None) render_prompt();
        if (toast_until_ms_ > now_ms && !toast_text_.empty()) {
            const auto& fg = active_fonts();
            int tw = 0;
            TTF_SizeUTF8(fg.body, toast_text_.c_str(), &tw, nullptr);
            auto* font = tw > 1110 ? fg.small : fg.body;
            if (font != fg.body) TTF_SizeUTF8(font, toast_text_.c_str(), &tw, nullptr);
            const int w = std::clamp(tw + 60, 400, 1180);
            SDL_Rect tr{(kLogicalW - w) / 2, toast_bottom_ ? 596 : 24, w, 48};
            draw_rounded_card(tr, SDL_Color{22, 58, 44, 245}, kGoodGreen, 10, 2);
            draw_text(font, toast_text_, kLogicalW / 2, tr.y + tr.h / 2, kTextPrimary, true, true);
        }
        if (fade_alpha_ > 0.005f) {
            deko_.draw_rect(0.0f, 0.0f, 1280.0f, 720.0f, 0, 0, 0,
                            static_cast<uint8_t>(std::clamp(fade_alpha_ * 255.0f, 0.0f, 255.0f)));
        }
        const uint64_t submitted_tick = deko_.end_frame();
        if (screen_ == UiScreen::Streaming) {
            if (render_start_tick_ != 0 && submitted_tick >= render_start_tick_) {
                const double cpu_ms = elapsed_ms(render_start_tick_, submitted_tick);
                render_cpu_ms_ = render_cpu_ms_ > 0.0 ? 0.75 * render_cpu_ms_ + 0.25 * cpu_ms : cpu_ms;
            }
            auto sample_frame = [&](const DecodedFrameNV12& frame) {
                const auto& timing = frame.timing;
                if (latency_samples_ == submit_samples_.size() || timing.received_tick == 0 ||
                    timing.decode_started_tick < timing.received_tick ||
                    submitted_tick < frame.decoded_tick) return;
                queue_samples_[latency_samples_] = elapsed_ms(timing.received_tick, timing.decode_started_tick);
                submit_samples_[latency_samples_++] = elapsed_ms(timing.received_tick, submitted_tick);
            };
            if (current_frame_submitted_) sample_frame(current_video_frame_);
            if (side_frame_submitted_) sample_frame(side_video_frame_);
            if (presentation_window_ms_ == 0) presentation_window_ms_ = now_ms;
            if (current_frame_submitted_ || side_frame_submitted_) ++presentation_count_;
            const uint64_t elapsed = now_ms - presentation_window_ms_;
            if (elapsed >= 500) {
                presentation_fps_ = 1000.0 * presentation_count_ / elapsed;
                presentation_window_ms_ = now_ms;
                presentation_count_ = 0;
                if (latency_samples_ > 0) {
                    const size_t index = (latency_samples_ * 95 + 99) / 100 - 1;
                    auto p95 = [index, count = latency_samples_](auto& values) {
                        std::nth_element(values.begin(), values.begin() + index, values.begin() + count);
                        return values[index];
                    };
                    queue_p95_ms_ = p95(queue_samples_);
                    submit_p95_ms_ = p95(submit_samples_);
                    if (now_ms - last_latency_log_ms_ >= 5000) {
                        logger_.info("Video timing p95 (" + std::to_string(latency_samples_) +
                                     " frames): decode queue " + std::to_string(queue_p95_ms_) +
                                     " ms, assembled frame to GPU submit " + std::to_string(submit_p95_ms_) + " ms");
                        last_latency_log_ms_ = now_ms;
                    }
                } else {
                    queue_p95_ms_ = submit_p95_ms_ = -1.0;
                }
                latency_samples_ = 0;
            }
        }
        render_start_tick_ = 0;
        if (current_frame_submitted_) {
            if (on_frame_result_) on_frame_result_(current_video_frame_.steam_frame_id, true);
            current_frame_submitted_ = current_frame_pending_ = false;
        }
        if (side_frame_submitted_) {
            if (on_frame_result_) on_frame_result_(side_video_frame_.steam_frame_id, true);
            side_frame_submitted_ = side_frame_pending_ = false;
        }
    }
    if (!keep_running) return false;
    if (screen_ == UiScreen::Streaming && !side_menu_open_ && config_.fast_vsync_input && in_focus) {
        if (!poll_stream_sdl_events()) return false;
        if (on_fast_input_) on_fast_input_();
    }
    return true;
}

void AppUI::cycle_selected_host(int dir) {
    if (config_.saved_hosts.empty()) return;
    int idx = 0;
    for (size_t i = 0; i < config_.saved_hosts.size(); ++i) {
        if (config_.matches_selection(config_.saved_hosts[i])) { idx = static_cast<int>(i); break; }
    }
    const int n = static_cast<int>(config_.saved_hosts.size());
    idx = (idx + dir + n) % n;
    config_.select_host(config_.saved_hosts[static_cast<size_t>(idx)]);
}

std::string AppUI::current_host_display() const {
    if (config_.saved_hosts.empty()) return i18n_.tr("lbl_host_auto");
    const SavedHost* sh = config_.selected_host();
    if (!sh) sh = &config_.saved_hosts.front();
    return sh->hostname.empty() ? sh->ip : (sh->hostname + " (" + sh->ip + ")");
}

std::string AppUI::preset_display_name(ProfilePreset p) const {
    switch (p) {
        case ProfilePreset::Low:      return i18n_.tr("preset_low");
        case ProfilePreset::Medium:   return i18n_.tr("preset_medium");
        case ProfilePreset::High:     return i18n_.tr("preset_high");
        case ProfilePreset::VeryHigh: return i18n_.tr("preset_very_high");
        case ProfilePreset::Custom:   return i18n_.tr("preset_custom");
    }
    return i18n_.tr("preset_high");
}

std::string AppUI::quality_display_name(QualityPreset q) const {
    switch (q) {
        case QualityPreset::Fast:      return i18n_.tr("qual_fast");
        case QualityPreset::Balanced:  return i18n_.tr("qual_balanced");
        case QualityPreset::Beautiful: return i18n_.tr("qual_beautiful");
    }
    return i18n_.tr("qual_balanced");
}

std::string AppUI::filter_display_name(VideoFilter f) const {
    switch (f) {
        case VideoFilter::Bilinear:      return "Bilinear";
        case VideoFilter::Lanczos2:      return "Lanczos2";
        case VideoFilter::Lanczos2Sharp: return "Lanczos2 + Sharp";
    }
    return "Lanczos2";
}

std::string AppUI::bitrate_display_name(int kbps) const {
    if (kbps <= 0) return i18n_.tr("val_auto");
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1) << (kbps / 1000.0) << " " << i18n_.tr("unit_mbps");
    return oss.str();
}

settings::BridgeSelection AppUI::bridge_selection(int step) const {
    return settings::bridge_selection(config_, telemetry_.routes, settings_tab_ == SettingsTab::BridgePair,
                                      bridge_host_id_, step);
}

void AppUI::cycle_bridge_host(int step) {
    const auto selection = bridge_selection(step);
    if (selection.count < 2 || pairing_host_id_) return;
    bridge_host_id_ = selection.host->client_id;
    sounds_.play(UiSfx::Move);
}

void AppUI::select_bridge_action() {
    if (pairing_host_id_) { show_toast("bridge_connecting"); return; }
    const auto* host = bridge_selection().host;
    if (settings_tab_ == SettingsTab::BridgePair) {
        if (host) configure_bridge(*host);
        else show_toast("bridge_first_steam");
    } else if (settings_focus_ == 0) {
        prompt_ = Prompt::Bridge;
    } else if (host && settings_focus_ == 1) {
        config_.select_host(*host);
        launch_stream_with_tutorial_check(0, true);
    } else if (host && settings_focus_ == 2) {
        host_to_forget_ = *host;
        unlink_bridge_only_ = true;
        sounds_.play(UiSfx::Warn);
    }
}

void AppUI::respond_to_prompt(bool accept) {
    const auto prompt = std::exchange(prompt_, Prompt::None);
    sounds_.play(accept ? UiSfx::Confirm : UiSfx::Back);
    if (prompt == Prompt::Update) updater_.respond(logger_, accept);
    else if (prompt == Prompt::Bridge && accept) open_settings(SettingsTab::BridgePair);
}

void AppUI::configure_bridge(const SavedHost& host) {
    if (!on_bridge_ || telemetry_.routes.get(host.client_id).recent() != Route::Lan) {
        show_toast("bridge_need_lan");
        return;
    }
    SwkbdConfig kbd;
    if (R_FAILED(swkbdCreate(&kbd, 0))) return;
    swkbdConfigMakePresetPassword(&kbd);
    swkbdConfigSetHeaderText(&kbd, i18n_.tr("bridge_code").c_str());
    swkbdConfigSetSubText(&kbd, host.hostname.c_str());
    swkbdConfigSetGuideText(&kbd, "32 × 0–9 / A–F");
    swkbdConfigSetStringLenMin(&kbd, 32);
    swkbdConfigSetStringLenMax(&kbd, 32);
    char code[129]{};
    const auto rc = swkbdShow(&kbd, code, sizeof(code));
    swkbdClose(&kbd);
    if (R_SUCCEEDED(rc) && code[0]) {
        if (on_bridge_(host, code)) pairing_host_id_ = host.client_id;
        else show_toast("bridge_pair_failed");
    }
    mbedtls_platform_zeroize(code, sizeof(code));
}

std::string AppUI::route_label(const StreamStats& stats) const {
    if (stats.route == Route::Unknown) return {};
    std::ostringstream label;
    label << (stats.route == Route::BridgeLanTest ? "LAN · Bridge" :
              stats.route == Route::Bridge ? "Internet · Bridge" :
              stats.route == Route::Lan ? "LAN" : "Direct") << "   |   Ping ";
    if (stats.ping_ms > 0) label << std::fixed << std::setprecision(1) << stats.ping_ms << " " << i18n_.tr("unit_ms");
    else label << "—";
    return label.str();
}

void AppUI::open_manual_ip_keyboard() {
    SwkbdConfig kbd;
    if (R_FAILED(swkbdCreate(&kbd, 0))) return;
    swkbdConfigMakePresetDefault(&kbd);
    swkbdConfigSetHeaderText(&kbd, i18n_.tr("row_enter_ip").c_str());
    swkbdConfigSetGuideText(&kbd, "192.168.1.100");
    if (!config_.selected_host_ip.empty()) {
        swkbdConfigSetInitialText(&kbd, config_.selected_host_ip.c_str());
    }
    swkbdConfigSetStringLenMax(&kbd, 15);
    char out_buf[32]{};
    if (R_SUCCEEDED(swkbdShow(&kbd, out_buf, sizeof(out_buf)))) {
        const std::string ip(out_buf);
        if (!ip.empty() && on_manual_ip_) {
            sounds_.play(UiSfx::Confirm);
            on_manual_ip_(ip);
        }
    }
    swkbdClose(&kbd);
}

void AppUI::prompt_host_stream_pin(bool rejected, const std::string& host_name) {
    SwkbdConfig kbd;
    if (R_FAILED(swkbdCreate(&kbd, 0))) {
        handle_action_back();
        return;
    }
    swkbdConfigMakePresetPassword(&kbd);
    swkbdConfigSetType(&kbd, SwkbdType_NumPad);
    swkbdConfigSetHeaderText(&kbd, i18n_.tr(rejected ? "host_pin_retry" : "host_pin_prompt").c_str());
    if (!host_name.empty()) {
        swkbdConfigSetSubText(&kbd, host_name.c_str());
    }
    swkbdConfigSetGuideText(&kbd, "1234");
    swkbdConfigSetStringLenMin(&kbd, 4);
    swkbdConfigSetStringLenMax(&kbd, 8);
    char out_buf[32]{};
    const Result rc = swkbdShow(&kbd, out_buf, sizeof(out_buf));
    swkbdClose(&kbd);
    if (R_SUCCEEDED(rc)) {
        const std::string pin(out_buf);
        if (AppConfig::is_valid_stream_pin(pin)) {
            if (on_submit_stream_pin_) on_submit_stream_pin_(pin);
            return;
        }
        show_toast("host_pin_invalid", 3800);
    }
    handle_action_back();
}

std::string AppUI::main_secondary_label() const {
    if (main_tab_ == 0) {
        return (tile_focus_ < main_host_tile_count()) ? "IP" : i18n_.tr("game_options");
    }
    if (tile_focus_ == 0) return "IP";
    return i18n_.tr("act_wake_pc");
}

void AppUI::handle_main_secondary() {
    if (main_tab_ == 0) {
        const int host_tiles = main_host_tile_count();
        if (tile_focus_ < host_tiles) {
            sounds_.play(UiSfx::Confirm);
            open_manual_ip_keyboard();
            return;
        }
        const auto index = static_cast<size_t>(tile_focus_ - host_tiles);
        const auto recent = config_.recent_games_for_selected();
        if (index >= recent.size()) return;
        const auto& game = recent[index];
        const auto* profile = config_.find_game_profile(game.game_id);
        game_profile_draft_ = profile ? *profile : GameProfile{game.game_id, config_.handheld, config_.docked};
        settings_game_ = game;
        game_profile_dirty_ = false;
        open_settings(SettingsTab::Game);
        sounds_.play(UiSfx::Confirm);
        return;
    }
    if (tile_focus_ == 0) {
        sounds_.play(UiSfx::Confirm);
        open_manual_ip_keyboard();
        return;
    }
    const auto index = static_cast<size_t>(tile_focus_ - 1);
    if (index < config_.saved_hosts.size()) wake_selected_host(config_.saved_hosts[index]);
}

bool AppUI::edit_wake_mac(SavedHost& host) {
    SwkbdConfig keyboard;
    if (R_FAILED(swkbdCreate(&keyboard, 0))) return false;
    swkbdConfigMakePresetDefault(&keyboard);
    swkbdConfigSetHeaderText(&keyboard, i18n_.tr("wake_mac_prompt").c_str());
    swkbdConfigSetGuideText(&keyboard, "00:11:22:33:44:55");
    swkbdConfigSetInitialText(&keyboard, host.wake_mac.c_str());
    swkbdConfigSetStringLenMax(&keyboard, 17);
    char input[32]{};
    const Result entered = swkbdShow(&keyboard, input, sizeof(input));
    swkbdClose(&keyboard);
    if (R_FAILED(entered)) return false;
    std::array<uint8_t, 6> parsed;
    if (!parse_mac_address(input, parsed)) {
        show_toast("wake_invalid_mac", 3800);
        return false;
    }
    host.wake_mac = input;
    config_.save(Platform::config_path());
    return true;
}

void AppUI::wake_selected_host(SavedHost& host) {
    if (host.wake_mac.empty() && !edit_wake_mac(host)) return;
    const bool sent = on_wake_ && on_wake_(host);
    show_toast(sent ? "wake_sent" : "wake_failed", 3800);
    sounds_.play(sent ? UiSfx::Confirm : UiSfx::Error);
}

void AppUI::prompt_forget_host() {
    if (!on_forget_host_ || config_.saved_hosts.empty()) return;
    unlink_bridge_only_ = false;
    picker_focus_ = std::clamp(picker_focus_, 0, static_cast<int>(config_.saved_hosts.size()) - 1);
    host_to_forget_ = config_.saved_hosts[static_cast<size_t>(picker_focus_)];
    sounds_.play(UiSfx::Warn);
}

void AppUI::confirm_forget_host() {
    const SavedHost host = std::exchange(host_to_forget_, {});
    if (std::exchange(unlink_bridge_only_, false)) {
        const bool removed = on_bridge_ && on_bridge_(host, {});
        if (removed) settings_focus_ = 0;
        else show_toast("bridge_remove_failed");
        sounds_.play(removed ? UiSfx::Confirm : UiSfx::Error);
        return;
    }
    const bool forgotten = on_forget_host_(host);
    if (forgotten) {
        tile_focus_ = 0;
        tile_scroll_ = tile_scroll_target_ = 0.0f;
    }
    show_toast(forgotten ? "host_forgotten" : "forget_host_failed", 3800);
    sounds_.play(forgotten ? UiSfx::Confirm : UiSfx::Error);
}

StreamProfile& AppUI::settings_profile(bool docked) {
    if (game_profile_draft_.game_id) return docked ? game_profile_draft_.docked : game_profile_draft_.handheld;
    return docked ? config_.docked : config_.handheld;
}

StreamProfile& AppUI::stream_profile() {
    for (auto& profile : config_.game_profiles) {
        if (profile.game_id == pending_stream_game_id_) {
            return AppConfig::is_docked_now() ? profile.docked : profile.handheld;
        }
    }
    return config_.active_profile();
}

void AppUI::adjust_setting(int row, int dir) {
    if (settings::bridge_page(settings_tab_)) { cycle_bridge_host(dir); return; }
    if (settings_tab_ == SettingsTab::About) return;
    if (settings_tab_ != SettingsTab::Volume) sounds_.play(UiSfx::Move);
    if (settings_tab_ == SettingsTab::Handheld || settings_tab_ == SettingsTab::Docked) {
        const bool is_dock = (settings_tab_ == SettingsTab::Docked);
        StreamProfile& prof = settings_profile(is_dock);
        if (game_profile_draft_.game_id) game_profile_dirty_ = true;
        switch (row) {
            case 0: {
                const int next = (static_cast<int>(prof.preset) + dir + 5) % 5;
                prof.apply_preset(static_cast<ProfilePreset>(next), is_dock);
                break;
            }
            case 1: {
                if (!is_dock) {
                    const StreamResolution order[3] = {StreamResolution::Res720p, StreamResolution::Res900p, StreamResolution::Res1080p};
                    int idx = 0;
                    for (int i = 0; i < 3; ++i) if (prof.resolution == order[i]) idx = i;
                    prof.set_resolution_manual(order[(idx + dir + 3) % 3], false);
                } else {
                    prof.set_resolution_manual(prof.resolution == StreamResolution::Res1440p ? StreamResolution::Res1080p : StreamResolution::Res1440p, true);
                }
                break;
            }
            case 2: prof.cycle_fps(dir); break;
            case 3: {
                // Bug 1 fix: cap manual bitrate steps at 50 Mbps + Auto (-1)
                static const int kSteps[] = {-1, 2500, 5000, 7500, 10000, 12500, 15000, 20000, 25000, 30000, 35000, 40000, 45000, 50000};
                constexpr int kN = sizeof(kSteps) / sizeof(kSteps[0]);
                int idx = 6;
                for (int i = 0; i < kN; ++i) if (prof.bitrate_kbps == kSteps[i]) { idx = i; break; }
                prof.set_bitrate_manual(kSteps[(idx + dir + kN) % kN], is_dock);
                break;
            }
            case 4: {
                int q = (static_cast<int>(prof.host_quality) - 1 + dir + 3) % 3;
                prof.set_host_quality_manual(static_cast<QualityPreset>(q + 1));
                break;
            }
            case 5: {
                int f = (static_cast<int>(prof.filter) + dir + 3) % 3;
                prof.set_filter_manual(static_cast<VideoFilter>(f));
                break;
            }
            case 6: {
                prof.dynamic_resolution = !prof.dynamic_resolution;
                break;
            }
            default: break;
        }
    } else if (settings_tab_ == SettingsTab::Network) {
        switch (row) {
            case 0:
                if (dir > 0) config_.codec = (config_.codec == CodecPreference::HEVC) ? CodecPreference::Auto : (config_.codec == CodecPreference::Auto ? CodecPreference::H264 : CodecPreference::HEVC);
                else config_.codec = (config_.codec == CodecPreference::HEVC) ? CodecPreference::H264 : (config_.codec == CodecPreference::H264 ? CodecPreference::Auto : CodecPreference::HEVC);
                break;
            case 1: config_.launch_mode = (config_.launch_mode == StreamLaunchMode::BigPicture) ? StreamLaunchMode::Desktop : StreamLaunchMode::BigPicture; break;
            case 2: config_.fec_enabled = !config_.fec_enabled; break;
            case 4: config_.auto_reconnect = !config_.auto_reconnect; break;
            default: break;
        }
    } else if (settings_tab_ == SettingsTab::Volume) {
        auto& value = row == 0 ? config_.ui_sound_volume : config_.stream_volume;
        value = std::clamp(value + dir, 0, 100);
        sounds_.set_volume(config_.ui_sound_volume);
        sounds_.play(UiSfx::Move);
    } else if (settings_tab_ == SettingsTab::Controls) {
        switch (row) {
            case 0: config_.overlay_enabled = !config_.overlay_enabled; break;
            case 1: config_.low_latency_video = !config_.low_latency_video; break;
            case 2: config_.low_latency_audio = !config_.low_latency_audio; break;
            case 3: config_.fast_vsync_input = !config_.fast_vsync_input; break;
            case 4: config_.touch_input_enabled = !config_.touch_input_enabled; break;
            case 5: config_.left_stick_deadzone = std::clamp(config_.left_stick_deadzone + dir * 2, 0, 30); break;
            case 6: config_.right_stick_deadzone = std::clamp(config_.right_stick_deadzone + dir * 2, 0, 30); break;
            default: break;
        }
    }
    config_.sync_legacy_from_active();
}

void AppUI::handle_action_up() {
    if (language_picker_open()) return;
    if (screen_ == UiScreen::Settings && !settings::tiles(settings_tab_).empty()) {
        settings_focus_ = settings::move_tile(settings_tab_, settings_focus_, 0, -1);
        sounds_.play(UiSfx::Move);
        return;
    }
    if (screen_ == UiScreen::HostPicker) {
        const int n = static_cast<int>(config_.saved_hosts.size());
        if (n > 0) { picker_focus_ = (picker_focus_ + n - 1) % n; sounds_.play(UiSfx::Move); }
    } else if (screen_ == UiScreen::Settings) {
        const int n = current_tab_row_count();
        settings_focus_ = (settings_focus_ + n - 1) % n;
        sounds_.play(UiSfx::Move);
    }
}

void AppUI::handle_action_down() {
    if (language_picker_open()) return;
    if (screen_ == UiScreen::Settings && !settings::tiles(settings_tab_).empty()) {
        settings_focus_ = settings::move_tile(settings_tab_, settings_focus_, 0, 1);
        sounds_.play(UiSfx::Move);
        return;
    }
    if (screen_ == UiScreen::HostPicker) {
        const int n = static_cast<int>(config_.saved_hosts.size());
        if (n > 0) { picker_focus_ = (picker_focus_ + 1) % n; sounds_.play(UiSfx::Move); }
    } else if (screen_ == UiScreen::Settings) {
        const int n = current_tab_row_count();
        settings_focus_ = (settings_focus_ + 1) % n;
        sounds_.play(UiSfx::Move);
    }
}

void AppUI::handle_action_left() {
    if (screen_ == UiScreen::Settings && !settings::tiles(settings_tab_).empty()) {
        settings_focus_ = settings::move_tile(settings_tab_, settings_focus_, -1, 0);
        sounds_.play(UiSfx::Move);
        return;
    }
    if (language_picker_open()) {
        config_.language_index = (config_.language_index + I18n::kLangCount - 1) % I18n::kLangCount;
        i18n_.set_language(config_.language_index);
        sounds_.play(UiSfx::Move);
    } else if (screen_ == UiScreen::FirstRunNetOffer) {
        net_offer_focus_ = 0;
        sounds_.play(UiSfx::Move);
    } else if (screen_ == UiScreen::MainMenu) {
        const int n = main_tile_count();
        if (n > 0 && tile_focus_ > 0) {
            --tile_focus_;
            center_main_tile();
            sounds_.play(UiSfx::Move);
        }
    } else if (screen_ == UiScreen::NetworkTest) {
        net_result_focus_ = (net_result_focus_ + 2) % 3;
        sounds_.play(UiSfx::Move);
    } else if (screen_ == UiScreen::Settings) {
        adjust_setting(settings_focus_, -1);
    }
}

void AppUI::handle_action_right() {
    if (screen_ == UiScreen::Settings && !settings::tiles(settings_tab_).empty()) {
        settings_focus_ = settings::move_tile(settings_tab_, settings_focus_, 1, 0);
        sounds_.play(UiSfx::Move);
        return;
    }
    if (language_picker_open()) {
        config_.language_index = (config_.language_index + 1) % I18n::kLangCount;
        i18n_.set_language(config_.language_index);
        sounds_.play(UiSfx::Move);
    } else if (screen_ == UiScreen::FirstRunNetOffer) {
        net_offer_focus_ = 1;
        sounds_.play(UiSfx::Move);
    } else if (screen_ == UiScreen::MainMenu) {
        const int n = main_tile_count();
        if (tile_focus_ + 1 < n) {
            ++tile_focus_;
            center_main_tile();
            sounds_.play(UiSfx::Move);
        }
    } else if (screen_ == UiScreen::NetworkTest) {
        net_result_focus_ = (net_result_focus_ + 1) % 3;
        sounds_.play(UiSfx::Move);
    } else if (screen_ == UiScreen::Settings) {
        adjust_setting(settings_focus_, 1);
    }
}

void AppUI::handle_action_confirm() {
    if (language_picker_open()) {
        confirm_language();
        return;
    }
    if (screen_ == UiScreen::HostPicker) {
        const int n = static_cast<int>(config_.saved_hosts.size());
        if (n > 0) {
            sounds_.play(UiSfx::Confirm);
            picker_focus_ = std::clamp(picker_focus_, 0, n - 1);
            config_.select_host(config_.saved_hosts[static_cast<size_t>(picker_focus_)]);
            begin_connect_to_host(config_.selected_host_ip, 0, true);
        } else {
            open_manual_ip_keyboard();
        }
        return;
    }
    if (screen_ == UiScreen::FirstRunNetOffer) {
        if (net_offer_focus_ == 0) {
            sounds_.play(UiSfx::Confirm);
            net_rec_applied_ = false;
            net_result_focus_ = 0;
            net_test_return_screen_ = UiScreen::MainMenu;
            screen_ = UiScreen::NetworkTest;
            if (on_net_test_) on_net_test_();
        } else {
            launch_stream_with_tutorial_check(0);
        }
        return;
    }
    if (screen_ == UiScreen::NetworkTest) {
        const NetTestStats nt = telemetry_.net_test_snapshot();
        if (nt.finished) {
            if (net_result_focus_ == 0) {
                sounds_.play(UiSfx::Notify);
                apply_net_test_recommendations();
                net_rec_applied_ = true;
                net_result_focus_ = 1;
            } else if (net_result_focus_ == 1) {
                launch_stream_with_tutorial_check(0);
            } else {
                sounds_.play(UiSfx::Confirm);
                net_rec_applied_ = false;
                net_result_focus_ = 0;
                if (on_net_test_) on_net_test_();
            }
        }
        return;
    }
    if (screen_ == UiScreen::MainMenu) {
        if (main_tab_ == 0) {
            if (config_.saved_hosts.empty()) {
                sounds_.play(UiSfx::Confirm);
                scan_hosts();
            } else if (tile_focus_ < static_cast<int>(config_.saved_hosts.size())) {
                config_.select_host(config_.saved_hosts[static_cast<size_t>(tile_focus_)]);
                begin_connect_to_host(config_.selected_host_ip, 0, true);
            } else {
                const auto recent_list = config_.recent_games_for_selected();
                const size_t g_idx = static_cast<size_t>(tile_focus_) - config_.saved_hosts.size();
                if (g_idx < recent_list.size()) {
                    if (config_.selected_host_ip.empty()) config_.select_host(config_.saved_hosts.front());
                    begin_connect_to_host(config_.selected_host_ip, recent_list[g_idx].game_id, false);
                }
            }
        } else {
            if (tile_focus_ == 0) {
                sounds_.play(UiSfx::Confirm);
                scan_hosts();
            } else {
                const size_t h_idx = static_cast<size_t>(tile_focus_ - 1);
                if (h_idx < config_.saved_hosts.size()) {
                    config_.select_host(config_.saved_hosts[h_idx]);
                    begin_connect_to_host(config_.selected_host_ip, 0, true);
                }
            }
        }
        return;
    }
    if (screen_ == UiScreen::Settings) {
        sounds_.play(UiSfx::Confirm);
        if (!settings::tiles(settings_tab_).empty()) {
            select_settings_tile();
        } else if (settings_tab_ == SettingsTab::Network && settings_focus_ == 3) {
            net_rec_applied_ = false;
            net_result_focus_ = 0;
            net_test_return_screen_ = UiScreen::Settings;
            screen_ = UiScreen::NetworkTest;
            if (on_net_test_) on_net_test_();
        } else if (settings_tab_ == SettingsTab::Network && settings_focus_ == settings::kBridgeRow) {
            open_settings(SettingsTab::Bridge);
        } else if (settings::bridge_page(settings_tab_)) {
            select_bridge_action();
        } else if (settings_tab_ == SettingsTab::About) {
            WebCommonConfig web{};
            if (R_FAILED(webPageCreate(&web, kRepository)) ||
                R_FAILED(webConfigSetWhitelist(&web, "^https://github[.]com/Onizuk0/switchlink(/.*)?$")) ||
                R_FAILED(webConfigShow(&web, nullptr))) show_toast("about_link_failed");
        } else if (settings_tab_ == SettingsTab::Network && settings_focus_ == 5) {
            for (auto& host : config_.saved_hosts) {
                if (config_.matches_selection(host)) {
                    edit_wake_mac(host);
                    break;
                }
            }
        } else if (settings_tab_ == SettingsTab::Logs) {
            if (logger_.clear()) log_clear_status_ = i18n_.tr("val_cleared");
        } else if (settings_tab_ == SettingsTab::Update) {
            updater_.start(logger_);
        } else {
            adjust_setting(settings_focus_, 1);
        }
    }
}

void AppUI::handle_action_back() {
    sounds_.play(UiSfx::Back);
    if (screen_ == UiScreen::HostPicker || screen_ == UiScreen::FirstRunNetOffer) {
        screen_ = UiScreen::MainMenu;
    } else if (screen_ == UiScreen::NetworkTest) {
        if (on_disconnect_) on_disconnect_();
        screen_ = net_test_return_screen_;
        if (on_resume_discovery_) on_resume_discovery_();
    } else if (screen_ == UiScreen::Settings) {
        if (settings_tab_ == SettingsTab::Language) {
            config_.language_index = language_before_picker_;
            i18n_.set_language(config_.language_index);
        }
        if (game_profile_draft_.game_id && game_profile_dirty_) config_.save_game_profile(game_profile_draft_);
        game_profile_dirty_ = false;
        config_.sync_legacy_from_active();
        config_.save(Platform::config_path());
        if (settings_tab_ == SettingsTab::Root || settings_tab_ == SettingsTab::Game) {
            game_profile_draft_ = {};
            settings_game_ = {};
            screen_ = UiScreen::MainMenu;
        } else {
            const auto parent = settings::parent(settings_tab_, settings_game_.game_id != 0);
            open_settings(parent.page, parent.focus);
        }
    } else if (screen_ == UiScreen::Streaming) {
        side_menu_open_ = false;
        prev_stream_touch_ = HidTouchScreenState{};
        clear_video_frame();
        if (on_disconnect_) on_disconnect_();
        shortcuts_.after_stream(config_);
        sounds_.resume();
        sounds_.play(UiSfx::Back);
        screen_ = UiScreen::MainMenu;
        fade_alpha_ = 1.0f;
        fade_dir_ = -1;
        if (on_resume_discovery_) on_resume_discovery_();
    }
}

void AppUI::handle_click_at(int x, int y) {
    if (prompt_ != Prompt::None) {
        if (point_in_rect(x, y, kPromptConfirm)) respond_to_prompt(true);
        else if (point_in_rect(x, y, kPromptCancel)) respond_to_prompt(false);
        return;
    }
    if (editor_.active()) { editor_.touch(x, y); return; }
    if (!host_to_forget_.ip.empty()) {
        if (point_in_rect(x, y, kPromptConfirm)) confirm_forget_host();
        if (point_in_rect(x, y, kPromptCancel)) {
            host_to_forget_ = {};
            sounds_.play(UiSfx::Back);
        }
        return;
    }
    if (language_picker_open()) {
        if (screen_ == UiScreen::Settings && point_in_rect(x, y, btn_settings_back_)) {
            handle_action_back();
            return;
        }
        if (point_in_rect(x, y, SDL_Rect{150, 200, 240, 240})) { handle_action_left(); return; }
        if (point_in_rect(x, y, SDL_Rect{890, 200, 240, 240})) { handle_action_right(); return; }
        if (point_in_rect(x, y, SDL_Rect{490, 170, 300, 300}) || point_in_rect(x, y, btn_first_run_ok_)) {
            handle_action_confirm();
        }
    } else if (screen_ == UiScreen::FirstRunNetOffer) {
        if (point_in_rect(x, y, btn_offer_run_)) { net_offer_focus_ = 0; handle_action_confirm(); }
        else if (point_in_rect(x, y, btn_offer_skip_)) { net_offer_focus_ = 1; handle_action_confirm(); }
    } else if (screen_ == UiScreen::MainMenu) {
        const auto tabs = main_tabs();
        for (int i = 0; i < 2; ++i) if (point_in_rect(x, y, tabs[i])) {
            main_tab_ = i;
            tile_focus_ = 0;
            tile_scroll_target_ = 0.f;
            sounds_.play(UiSfx::Notify);
            return;
        }
        if (point_in_rect(x, y, btn_main_secondary_)) { handle_main_secondary(); return; }
        if (point_in_rect(x, y, btn_main_scan_) && on_scan_hosts_) { sounds_.play(UiSfx::Notify); scan_hosts(); return; }
        if (point_in_rect(x, y, btn_main_home_)) { trigger_home_shortcut_install(); return; }
        if (point_in_rect(x, y, btn_main_settings_)) {
            sounds_.play(UiSfx::Confirm);
            open_settings(SettingsTab::Root);
            return;
        }
        const int n = main_tile_count();
        for (int i = 0; i < n; ++i) {
            auto tile = main_tile_rect(i, i == tile_focus_);
            tile.x -= static_cast<int>(tile_scroll_);
            if (point_in_rect(x, y, tile)) {
                tile_focus_ = i;
                center_main_tile();
                handle_action_confirm();
                return;
            }
        }
    } else if (screen_ == UiScreen::HostPicker) {
        const int n = static_cast<int>(config_.saved_hosts.size());
        if (n > 0 && point_in_rect(x, y, btn_forget_host_)) {
            prompt_forget_host();
            return;
        }
        const int first = std::max(0, picker_focus_ - 4);
        for (int i = first; i < std::min(n, first + 5); ++i) {
            SDL_Rect r{180, 146 + (i - first) * 84, 920, 72};
            if (point_in_rect(x, y, r)) { picker_focus_ = i; handle_action_confirm(); return; }
        }
        if (point_in_rect(x, y, SDL_Rect{240, 582, 360, 52}) && on_scan_hosts_) { sounds_.play(UiSfx::Notify); on_scan_hosts_(); }
        else if (point_in_rect(x, y, SDL_Rect{680, 582, 360, 52})) open_manual_ip_keyboard();
    } else if (screen_ == UiScreen::Settings) {
        if (point_in_rect(x, y, btn_settings_back_)) { handle_action_back(); return; }
        if (settings_tab_ == SettingsTab::About) {
            if (point_in_rect(x, y, kRepositoryButton)) handle_action_confirm();
            return;
        }
        if (settings::bridge_page(settings_tab_)) {
            if (point_in_rect(x, y, kBridgePrevious)) { cycle_bridge_host(-1); return; }
            if (point_in_rect(x, y, kBridgeNext)) { cycle_bridge_host(1); return; }
        }
        if (settings_tab_ == SettingsTab::Game && btn_customize_.w && point_in_rect(x, y, btn_customize_)) {
            settings_focus_ = 1;
            editor_.open();
            return;
        }
        const auto tiles = settings::tiles(settings_tab_);
        if (!tiles.empty()) {
            for (size_t i = 0; i < tiles.size(); ++i) {
                if (!point_in_rect(x, y, settings_tile_rect(i))) continue;
                settings_focus_ = i;
                handle_action_confirm();
                break;
            }
            return;
        }
        if (settings::quality(settings_tab_) && y >= 54 && y < 115 && x >= 300 && x < 980) {
            settings_tab_ = x < 640 ? SettingsTab::Handheld : SettingsTab::Docked;
            sounds_.play(UiSfx::Notify);
            return;
        }
        for (int i = 0; i < current_tab_row_count(); ++i) {
            auto row = settings_row_rect(i);
            if (point_in_rect(x, y, row)) {
                settings_focus_ = i;
                if (settings_tab_ == SettingsTab::Volume) {
                    const int value = std::clamp((x - row.x - 20) * 100 / (row.w - 40), 0, 100);
                    adjust_setting(i, value - (i == 0 ? config_.ui_sound_volume : config_.stream_volume));
                } else {
                    handle_action_confirm();
                }
                return;
            }
        }
    } else if (screen_ == UiScreen::NetworkTest) {
        if (telemetry_.net_test_snapshot().finished) {
            if (point_in_rect(x, y, SDL_Rect{56, 582, 368, 52})) { net_result_focus_ = 0; handle_action_confirm(); }
            else if (point_in_rect(x, y, SDL_Rect{456, 582, 368, 52})) { net_result_focus_ = 1; handle_action_confirm(); }
            else if (point_in_rect(x, y, SDL_Rect{856, 582, 368, 52})) { net_result_focus_ = 2; handle_action_confirm(); }
        }
    }
}

void AppUI::render_first_run() {
    render_language_picker(true);
}

bool AppUI::language_picker_open() const {
    return screen_ == UiScreen::FirstRunLanguage ||
           (screen_ == UiScreen::Settings && settings_tab_ == SettingsTab::Language);
}

void AppUI::confirm_language() {
    sounds_.play(UiSfx::Confirm);
    if (screen_ == UiScreen::FirstRunLanguage) {
        config_.first_run = false;
        config_.save(Platform::config_path());
        if (on_scan_hosts_) on_scan_hosts_();
        screen_ = UiScreen::MainMenu;
    } else {
        config_.save(Platform::config_path());
        const auto parent = settings::parent(SettingsTab::Language, false);
        open_settings(parent.page, parent.focus);
    }
}

void AppUI::render_language_picker(bool first_run) {
    const auto& fg = active_fonts();
    if (first_run)
        draw_text(fg.title, i18n_.tr("welcome_title"), kLogicalW / 2, 76, kTextPrimary, true, true);
    draw_text(fg.body, i18n_.tr("welcome_sub"), kLogicalW / 2, 124, kTextMuted, true, true);

    const int cur = config_.language_index;
    const int slots[3] = {
        (cur + I18n::kLangCount - 1) % I18n::kLangCount,
        cur,
        (cur + 1) % I18n::kLangCount
    };
    const SDL_Rect rects[3] = {
        SDL_Rect{150, 200, 240, 240},
        SDL_Rect{490, 170, 300, 300},
        SDL_Rect{890, 200, 240, 240}
    };

    for (int s = 0; s < 3; ++s) {
        const bool is_center = (s == 1);
        const int lang_idx = slots[s];
        draw_rounded_card(rects[s], is_center ? kCardFocus : kCardColor,
                          is_center ? kBorderFocus : kBorderNormal, 14, is_center ? 4 : 2);
        const float flag_sz = is_center ? 136.0f : 104.0f;
        draw_icon("flags", flag_code_for_lang(lang_idx),
                  rects[s].x + (rects[s].w - flag_sz) * 0.5f,
                  rects[s].y + (is_center ? 44.0f : 38.0f),
                  flag_sz, flag_sz);
        const auto& lfg = fonts_for_lang(lang_idx);
        draw_text(is_center ? lfg.title : lfg.body,
                  I18n::language_native_name(lang_idx),
                  rects[s].x + rects[s].w / 2,
                  rects[s].y + rects[s].h - (is_center ? 54 : 44),
                  is_center ? kTextPrimary : kTextMuted, true, true);
    }

    for (int i = 0; i < I18n::kLangCount; ++i) {
        const bool act = (i == cur);
        SDL_Rect dot{532 + i * 30, 506, act ? 16 : 10, act ? 16 : 10};
        draw_rect(dot, act ? kGoodGreen : kBorderNormal, SDL_Color{0, 0, 0, 0}, 0);
    }

    draw_rounded_card(btn_first_run_ok_, kAccentColor, kBorderFocus, 10, 3);
    draw_text(fg.body, i18n_.tr("act_select"),
              btn_first_run_ok_.x + btn_first_run_ok_.w / 2,
              btn_first_run_ok_.y + btn_first_run_ok_.h / 2,
              kTextPrimary, true, true);

    draw_footer({{"a", i18n_.tr("act_select")}, {"dpad_left", ""}, {"dpad_right", i18n_.tr("act_change")}},
                first_run ? std::vector<std::pair<std::string, std::string>>{} :
                std::vector<std::pair<std::string, std::string>>{{"b", i18n_.tr("act_back")}});
}

void AppUI::render_first_run_net_offer() {
    const auto& fg = active_fonts();
    SDL_Rect panel{180, 130, 920, 430};
    draw_rounded_card(panel, kCardColor, kBorderFocus, 14, 3);

    draw_icon("icons", "network-check", kLogicalW / 2 - 32.0f, 154.0f, 64.0f, 64.0f);
    draw_text(fg.title, i18n_.tr("net_offer_title"), kLogicalW / 2, 246, kTextPrimary, true, true);
    draw_text(fg.body, current_host_display(), kLogicalW / 2, 294, kGoodGreen, true, true);
    draw_text_wrapped(fg.body, i18n_.tr("net_offer_sub"), 230, 342, 820, 30, kTextMuted, true);

    const bool run_foc = (net_offer_focus_ == 0);
    draw_rounded_card(btn_offer_run_, run_foc ? kAccentColor : kPanelColor,
                      run_foc ? kBorderFocus : kBorderNormal, 10, run_foc ? 3 : 1);
    draw_text(fg.body, i18n_.tr("row_net_test"),
              btn_offer_run_.x + btn_offer_run_.w / 2,
              btn_offer_run_.y + btn_offer_run_.h / 2, kTextPrimary, true, true);

    const bool skip_foc = (net_offer_focus_ == 1);
    draw_rounded_card(btn_offer_skip_, skip_foc ? kAccentColor : kPanelColor,
                      skip_foc ? kBorderFocus : kBorderNormal, 10, skip_foc ? 3 : 1);
    draw_text(fg.body, i18n_.tr("btn_connect_now"),
              btn_offer_skip_.x + btn_offer_skip_.w / 2,
              btn_offer_skip_.y + btn_offer_skip_.h / 2, kTextPrimary, true, true);

    draw_footer({{"a", i18n_.tr("act_select")}, {"b", i18n_.tr("act_back")}}, {});
}

void AppUI::render_hotkeys_tutorial_popup() {
    const auto& fg = active_fonts();
    deko_.draw_rect(0.0f, 0.0f, 1280.0f, 720.0f, 0, 0, 0, 185);
    SDL_Rect panel{220, 140, 840, 440};
    draw_rounded_card(panel, kCardColor, kBorderFocus, 14, 3);

    draw_icon("icons", "info", kLogicalW / 2 - 28.0f, 166.0f, 56.0f, 56.0f);
    draw_text(fg.title, i18n_.tr("tut_title"), kLogicalW / 2, 248, kTextPrimary, true, true);

    // Row 1: L + R + (-)
    SDL_Rect r1{260, 294, 760, 68};
    draw_rounded_card(r1, kPanelColor, kBorderNormal, 8, 1);
    draw_icon("buttons", "l", 284.0f, 310.0f, 36.0f, 36.0f);
    draw_text(fg.body, "+", 332, 328, kTextMuted, true, true);
    draw_icon("buttons", "r", 346.0f, 310.0f, 36.0f, 36.0f);
    draw_text(fg.body, "+", 394, 328, kTextMuted, true, true);
    draw_icon("buttons", "minus", 408.0f, 310.0f, 36.0f, 36.0f);
    draw_text(fg.small, i18n_.tr("tut_steam_menu"), 468, 328, kTextPrimary, false, true);

    // Row 2: L + R + (+)
    SDL_Rect r2{260, 376, 760, 68};
    draw_rounded_card(r2, kPanelColor, kBorderNormal, 8, 1);
    draw_icon("buttons", "l", 284.0f, 392.0f, 36.0f, 36.0f);
    draw_text(fg.body, "+", 332, 410, kTextMuted, true, true);
    draw_icon("buttons", "r", 346.0f, 392.0f, 36.0f, 36.0f);
    draw_text(fg.body, "+", 394, 410, kTextMuted, true, true);
    draw_icon("buttons", "plus", 408.0f, 392.0f, 36.0f, 36.0f);
    draw_text(fg.small, i18n_.tr("tut_app_menu"), 468, 410, kTextPrimary, false, true);

    SDL_Rect bok{450, 480, 380, 64};
    draw_rounded_card(bok, kAccentColor, kBorderFocus, 10, 3);
    draw_icon("buttons", "a", bok.x + 26.0f, bok.y + 14.0f, 36.0f, 36.0f);
    draw_text(fg.body, i18n_.tr("tut_ok"), bok.x + bok.w / 2 + 16, bok.y + bok.h / 2, kTextPrimary, true, true);
}

void AppUI::render_desktop_fail_popup() {
    const auto& fg = active_fonts();
    deko_.draw_rect(0.0f, 0.0f, 1280.0f, 720.0f, 0, 0, 0, 205);
    SDL_Rect panel{190, 140, 900, 440};
    draw_rounded_card(panel, SDL_Color{24, 28, 46, 252}, SDL_Color{235, 85, 95, 255}, 14, 3);
    draw_icon("icons", "error", kLogicalW / 2 - 36.0f, 168.0f, 72.0f, 72.0f);
    draw_text(fg.title, i18n_.tr("desktop_fail_title"), kLogicalW / 2, 268, SDL_Color{255, 110, 120, 255}, true, true);
    draw_text_wrapped(fg.body, i18n_.tr("desktop_fail_body"), 240, 316, 800, 30, kTextPrimary, true);
    SDL_Rect bok{460, 488, 360, 62};
    draw_rounded_card(bok, kAccentColor, kBorderFocus, 10, 3);
    draw_icon("buttons", "a", bok.x + 28.0f, bok.y + 15.0f, 32.0f, 32.0f);
    draw_text(fg.body, i18n_.tr("tut_ok"), bok.x + bok.w / 2 + 14, bok.y + bok.h / 2, kTextPrimary, true, true);
}

void AppUI::render_forget_host_popup() {
    const auto& fg = active_fonts();
    deko_.draw_rect(0.0f, 0.0f, 1280.0f, 720.0f, 0, 0, 0, 200);
    draw_rounded_card(SDL_Rect{210, 200, 860, 340}, kCardColor, kWarnYellow, 14, 3);
    draw_text(fg.title, unlink_bridge_only_ ? "SwitchLink Bridge" : i18n_.tr("forget_host_title"),
              kLogicalW / 2, 250, kTextPrimary, true, true);
    const std::string host = host_to_forget_.hostname.empty() ? host_to_forget_.ip : host_to_forget_.hostname;
    draw_text_wrapped(fg.body, host, 256, 286, 768, 30, kTextPrimary, true);
    draw_text_wrapped(fg.small, i18n_.tr(unlink_bridge_only_ ? "desc_bridge_remove" : "forget_host_body"),
                      256, 377, 768, 26, kTextMuted, true);
    draw_rounded_card(kPromptCancel, kPanelColor, kBorderNormal, 10, 1);
    draw_rounded_card(kPromptConfirm, kCardFocus, kWarnYellow, 10, 2);
    draw_button_hint("b", i18n_.tr("act_back"), kPromptCancel.x + 24, kPromptCancel.y + kPromptCancel.h / 2);
    draw_button_hint("a", i18n_.tr(unlink_bridge_only_ ? "bridge_remove" : "act_forget_host"),
                     kPromptConfirm.x + 24, kPromptConfirm.y + kPromptConfirm.h / 2);
}

void AppUI::render_applet_warning_popup() {
    const auto& fg = active_fonts();
    deko_.draw_rect(0.0f, 0.0f, 1280.0f, 720.0f, 0, 0, 0, 200);
    SDL_Rect panel{210, 150, 860, 420};
    draw_rounded_card(panel, SDL_Color{22, 30, 48, 250}, kWarnYellow, 14, 3);
    draw_icon("icons", "error", kLogicalW / 2 - 36.0f, 178.0f, 72.0f, 72.0f);
    draw_text(fg.title, i18n_.tr("applet_warn_title"), kLogicalW / 2, 280, kWarnYellow, true, true);
    draw_text_wrapped(fg.body, i18n_.tr("applet_warn_body"), 260, 326, 760, 30, kTextPrimary, true);
    SDL_Rect bok{460, 476, 360, 62};
    draw_rounded_card(bok, kAccentColor, kBorderFocus, 10, 3);
    draw_icon("buttons", "a", bok.x + 28.0f, bok.y + 15.0f, 32.0f, 32.0f);
    draw_text(fg.body, i18n_.tr("tut_ok"), bok.x + bok.w / 2 + 14, bok.y + bok.h / 2, kTextPrimary, true, true);
}

std::array<SDL_Rect, 2> AppUI::main_tabs() const {
    // Measure both labels at their largest size. Neither slot depends on focus.
    int a = 0, b = 0;
    TTF_SizeUTF8(active_fonts().title, i18n_.tr("tab_main_games").c_str(), &a, nullptr);
    TTF_SizeUTF8(active_fonts().title, i18n_.tr("tab_main_users").c_str(), &b, nullptr);
    constexpr int gap = 96;
    int left = (kLogicalW - a - b - gap) / 2;
    return {{{left, 6, a, 64}, {left + a + gap, 6, b, 64}}};
}

void AppUI::render_main_menu() {
    const auto& fg = active_fonts();
    const StreamProfile& prof = config_.active_profile();

    draw_vgradient(0.0f, 0.0f, 1280.0f, 96.0f, 0, 0, 0, 215, 0, 18);
    const auto tabs = main_tabs();
    draw_icon("buttons", "l", tabs[0].x - 56, 22, 32, 32, 220);
    draw_icon("buttons", "r", tabs[1].x + tabs[1].w + 24, 22, 32, 32, 220);
    for (int i = 0; i < 2; ++i) {
        const bool selected = i == main_tab_;
        draw_text(selected ? fg.title : fg.body, i18n_.tr(i ? "tab_main_users" : "tab_main_games"),
                  tabs[i].x + tabs[i].w / 2, 38, selected ? kTextPrimary : kTextMuted, true, true);
    }
    deko_.draw_rect(std::lerp(float(tabs[0].x), float(tabs[1].x), main_tab_pos_), 62,
                    std::lerp(float(tabs[0].w), float(tabs[1].w), main_tab_pos_), 3, 120, 202, 255, 245);

    auto route_badge = [&](const SavedHost& host, const SDL_Rect& tile) {
        const auto state = telemetry_.routes.get(host.client_id);
        const auto route = state.recent();
        const bool live = route != Route::Unknown;
        const char* label = live ? (route == Route::Lan ? "LAN" : "Direct") :
                            (state.linked ? "Bridge · Auto" : "—");
        draw_text(fg.small, label, tile.x + 18, tile.y + 33, live ? kGoodGreen : kTextMuted, false, true);
    };

    // 2. Middle 80% Area: square PC tiles and landscape game covers
    const int n_tiles = main_tile_count();
    tile_focus_ = std::clamp(tile_focus_, 0, std::max(0, n_tiles - 1));
    const auto recent_list = config_.recent_games_for_selected();

    for (int i = 0; i < n_tiles; ++i) {
        const bool foc = (tile_focus_ == i);
        auto tile = main_tile_rect(i, foc);
        tile.x -= static_cast<int>(tile_scroll_);
        if (tile.x + tile.w < -20 || tile.x > kLogicalW + 20) continue;

        draw_rounded_card(tile, foc ? kCardFocus : kCardColor,
                          foc ? kBorderFocus : kBorderNormal, 16, foc ? 4 : 2);

        if (main_tab_ == 0) {
            if (config_.saved_hosts.empty()) {
                const float isz = foc ? 156.0f : 140.0f;
                draw_icon("icons", "add",
                          tile.x + (tile.w - isz) * 0.5f, tile.y + 58.0f, isz, isz);
                draw_text_wrapped(fg.body, i18n_.tr("tile_add_pc"),
                                  tile.x + 24, tile.y + 236, tile.w - 48, 28, kTextPrimary, true);
            } else if (i < static_cast<int>(config_.saved_hosts.size())) {
                const auto& h = config_.saved_hosts[static_cast<size_t>(i)];
                route_badge(h, tile);
                const bool is_sel = config_.matches_selection(h);
                const float isz = foc ? 156.0f : 140.0f;
                draw_icon("icons", "desktop",
                          tile.x + (tile.w - isz) * 0.5f, tile.y + 58.0f, isz, isz);
                draw_text_wrapped(fg.body, i18n_.tr("tile_connect_pc"),
                                  tile.x + 24, tile.y + 232, tile.w - 48, 28, kTextPrimary, true);
                draw_text(fg.small, h.hostname.empty() ? h.ip : h.hostname,
                          tile.x + tile.w / 2, tile.y + tile.h - 36, kGoodGreen, true, true);
                if (config_.saved_hosts.size() > 1 && is_sel) {
                    draw_icon("icons", "check", tile.x + tile.w - 52.0f, tile.y + 16.0f, 36.0f, 36.0f);
                }
            } else {
                const auto& g = recent_list[static_cast<size_t>(i) - config_.saved_hosts.size()];
                DekoTexture* cov = get_or_load_cover(g.game_id);
                const int pad = cover_pad(foc);
                const int cw = tile.w - pad * 2;
                const int ch = tile.h - kCaptionInset - pad;
                if (cov) {
                    // Fallback header.jpg images may be wider than a capsule.
                    const float scale = std::min(float(cw) / cov->width, float(ch) / cov->height);
                    const float w = cov->width * scale, h = cov->height * scale;
                    deko_.draw_texture(cov, tile.x + pad + (cw - w) * 0.5f,
                                       tile.y + pad + (ch - h) * 0.5f, w, h);
                } else {
                    SDL_Rect ph{tile.x + pad, tile.y + pad, cw, ch};
                    draw_rect(ph, kHintBgColor, kBorderNormal, 1);
                    draw_icon("icons", "desktop", ph.x + (ph.w - 96.0f) * 0.5f, ph.y + (ph.h - 96.0f) * 0.5f, 96.0f, 96.0f);
                }
                // Dark bottom caption bar inside tile
                deko_.draw_rect(static_cast<float>(tile.x + pad), static_cast<float>(tile.y + pad + ch),
                                static_cast<float>(cw), static_cast<float>(tile.h - pad * 2 - ch), 10, 16, 28, 242);
                draw_text_wrapped(fg.body, g.title, tile.x + 16, tile.y + pad + ch + 14, tile.w - 32, 26,
                                  foc ? kGoodGreen : kTextPrimary, true);
            }
        } else {
            if (i == 0) {
                const float isz = foc ? 156.0f : 140.0f;
                draw_icon("icons", "add", tile.x + (tile.w - isz) * 0.5f, tile.y + 68.0f, isz, isz);
                draw_text_wrapped(fg.body, i18n_.tr("tile_add_pc"),
                                  tile.x + 24, tile.y + 248, tile.w - 48, 28, kTextPrimary, true);
            } else {
                const auto& h = config_.saved_hosts[static_cast<size_t>(i - 1)];
                route_badge(h, tile);
                const bool is_sel = config_.matches_selection(h);
                const float isz = foc ? 148.0f : 134.0f;
                draw_icon("icons", "desktop", tile.x + (tile.w - isz) * 0.5f, tile.y + 52.0f, isz, isz);
                draw_text_wrapped(fg.body, h.hostname.empty() ? h.ip : h.hostname,
                                  tile.x + 22, tile.y + 224, tile.w - 44, 28, kTextPrimary, true);
                draw_text(fg.small, h.ip, tile.x + tile.w / 2, tile.y + tile.h - 40, kTextMuted, true, true);
                if (is_sel) {
                    draw_icon("icons", "check", tile.x + tile.w - 52.0f, tile.y + 16.0f, 36.0f, 36.0f);
                }
            }
        }
    }

    // 3. Bottom 10% Footer: solid black fill, left actions, center active preset summary, right globals
    deko_.draw_rect(0.0f, 652.0f, 1280.0f, 68.0f, 6, 8, 14, 248);
    deko_.draw_rect(0.0f, 652.0f, 1280.0f, 1.0f, 64, 92, 138, 150);

    const std::string act_a = (main_tab_ == 0 && !config_.saved_hosts.empty() &&
                               tile_focus_ >= static_cast<int>(config_.saved_hosts.size()))
                              ? i18n_.tr("act_launch")
                              : i18n_.tr("act_select");
    int lx = 28;
    lx += draw_button_hint("a", act_a, lx, 686, false);
    const int secondary_w = draw_button_hint("x", main_secondary_label(), lx, 686, false);
    btn_main_secondary_ = {lx - 11, 652, secondary_w, 68};
    lx += secondary_w;

    int rx = 1252;
    auto right_hint = [&](const char* button, const std::string& label) {
        const int width = draw_button_hint(button, label, rx, 686, true);
        rx -= width;
        return SDL_Rect{rx + 11, 652, width, 68};
    };
    btn_main_settings_ = right_hint("plus", i18n_.tr("btn_settings"));
    btn_main_home_ = right_hint("minus", "HOME");
    btn_main_scan_ = right_hint("y", i18n_.tr("act_rescan"));

    const std::string preset_summary =
        preset_display_name(prof.preset) + ", " +
        AppConfig::resolution_to_string(prof.resolution) + ", " +
        bitrate_display_name(prof.bitrate_kbps) + ", " +
        AppConfig::codec_to_string(config_.codec);
    int summary_w = 0;
    TTF_SizeUTF8(fg.small, preset_summary.c_str(), &summary_w, nullptr);
    if (summary_w <= rx - lx) {
        const int left = std::clamp(610 - summary_w / 2, lx, rx - summary_w);
        draw_text(fg.small, preset_summary, left, 686, SDL_Color{188, 208, 236, 235}, false, true);
    } else {
        const SDL_Color color{188, 208, 236, 235};
        draw_text(fg.small, preset_display_name(prof.preset) + " · " + AppConfig::resolution_to_string(prof.resolution),
                  (lx + rx) / 2, 674, color, true, true);
        draw_text(fg.small, bitrate_display_name(prof.bitrate_kbps) + " · " + AppConfig::codec_to_string(config_.codec),
                  (lx + rx) / 2, 698, color, true, true);
    }
}

void AppUI::scan_hosts() {
    if (screen_ != UiScreen::HostPicker) {
        screen_ = UiScreen::HostPicker;
        picker_focus_ = 0;
        for (size_t i = 0; i < config_.saved_hosts.size(); ++i) {
            if (config_.matches_selection(config_.saved_hosts[i])) {
                picker_focus_ = static_cast<int>(i);
                break;
            }
        }
    }
    if (on_scan_hosts_) on_scan_hosts_();
}

void AppUI::render_host_picker() {
    const auto& fg = active_fonts();
    draw_text(fg.title, i18n_.tr("picker_title"), kLogicalW / 2, 44, kTextPrimary, true, false);
    draw_text(fg.small, i18n_.tr("picker_scanning"), kLogicalW / 2, 98, kGoodGreen, true, false);

    const int n = static_cast<int>(config_.saved_hosts.size());
    if (n == 0) {
        SDL_Rect box{180, 200, 920, 200};
        draw_rounded_card(box, kPanelColor, kBorderNormal, 14, 2);
        draw_icon("icons", "network-check", kLogicalW / 2 - 32.0f, 232.0f, 64.0f, 64.0f);
        draw_text(fg.body, i18n_.tr("status_searching"), kLogicalW / 2, 336, kTextMuted, true, true);
    } else {
        picker_focus_ = std::clamp(picker_focus_, 0, n - 1);
        const int first = std::max(0, picker_focus_ - 4);
        for (int i = first; i < std::min(n, first + 5); ++i) {
            const auto& h = config_.saved_hosts[static_cast<size_t>(i)];
            const bool foc = (picker_focus_ == i);
            SDL_Rect r{180, 146 + (i - first) * 84, 920, 72};
            draw_rounded_card(r, foc ? kCardFocus : kCardColor,
                              foc ? kBorderFocus : kBorderNormal, 12, foc ? 3 : 1);
            draw_icon("icons", h.paired ? "wifi-4-bar" : "wifi-2-bar", r.x + 20.0f, r.y + 16.0f, 40.0f, 40.0f);
            const std::string title = h.hostname.empty() ? h.ip : h.hostname;
            const std::string addr_label = (h.port != 0 && h.port != 27036)
                                           ? (h.ip + ":" + std::to_string(h.port))
                                           : h.ip;
            draw_text(fg.body, title, r.x + 76, r.y + 36, kTextPrimary, false, true);
            draw_text(fg.body, addr_label, r.x + r.w - 280, r.y + 36, foc ? kGoodGreen : kTextMuted, false, true);
        }
    }

    draw_footer(
        {{"a", i18n_.tr("act_select")}, {"b", i18n_.tr("act_back")}},
        {{"y", i18n_.tr("act_rescan")}, {"x", i18n_.tr("btn_enter_ip")}}
    );
    if (n > 0 && on_forget_host_) {
        const int x = 485;
        const int width = draw_button_hint("plus", i18n_.tr("act_forget_host"), x, 687, false);
        btn_forget_host_ = {x - 12, 654, width + 12, 66};
    }
}

SDL_Rect AppUI::settings_tile_rect(int index) const {
    const bool grid = settings_tab_ == SettingsTab::App;
    const int cols = settings::columns(settings_tab_);
    const int w = grid ? 306 : (cols == 4 ? 270 : 330), h = grid ? 218 : 314;
    constexpr int gap = 28;
    const int x = (kLogicalW - cols * w - (cols - 1) * gap) / 2 + (w + gap) * (index % cols);
    const int y = 360 - (grid ? h + gap / 2 : h / 2) + (h + gap) * (index / cols);
    const int lift = std::lround(settings_lift_[index] * 7);
    const int enter = std::lround((1.f - settings_entrance_) * (16 + 4 * index));
    return {x - lift, y + enter - 2 * lift, w + lift * 2, h + lift * 2};
}

SDL_Rect AppUI::settings_row_rect(int index) const {
    const int count = current_tab_row_count();
    if (settings::bridge_page(settings_tab_)) return {650, 320 - count * 42 + index * 84, 550, 70};
    const int step = count == 2 ? 116 : (count == 1 ? 80 : 72);
    const int start = count <= 2 ? 360 - count * step / 2 : 124;
    const int slide = std::lround((1.f - settings_entrance_) * (14 + 2 * index));
    return {56 - slide, start + index * step, 720, step - 12};
}

std::string AppUI::settings_heading() const {
    std::string title = i18n_.tr("settings_title");
    if (settings_tab_ == SettingsTab::Root) return title;
    const auto path = [&](const std::string& part) { title += " / " + part; };
    if (settings_game_.game_id) path(settings_game_.title);
    if (settings::quality(settings_tab_)) path(i18n_.tr("stream_quality"));
    else if (settings_tab_ == SettingsTab::About) path(i18n_.tr("about_title"));
    else if (settings_tab_ == SettingsTab::Network || settings::bridge_page(settings_tab_)) {
        path(i18n_.tr("tab_network"));
        if (settings::bridge_page(settings_tab_)) path("Bridge");
        if (settings_tab_ == SettingsTab::BridgePair) path(i18n_.tr("bridge_add_pc"));
    }
    else if (settings_tab_ != SettingsTab::Game) {
        path(i18n_.tr("tab_app"));
        for (auto tile : settings::tiles(SettingsTab::App)) {
            if (tile.action == settings_tab_) path(i18n_.tr(tile.label));
        }
    }
    return title;
}

void AppUI::render_settings_tiles() {
    const auto& fg = active_fonts();
    const auto items = settings::tiles(settings_tab_);
    const bool compact = items.size() == 6;
    for (int i = 0; i < static_cast<int>(items.size()); ++i) {
        const auto& tile = items[i];
        const auto r = settings_tile_rect(i);
        const bool focused = i == settings_focus_;
        const float lift = settings_lift_[i];
        const int cx = r.x + r.w / 2;
        draw_rounded_card(r, focused ? kCardFocus : kPanelColor, focused ? kBorderFocus : kBorderNormal,
                          12, focused ? 3 : 1);
        draw_vgradient(r.x + 3, r.y + 3, r.w - 6, r.h * .56f, 142, 200, 255,
                       static_cast<uint8_t>(15 + 28 * lift), 0);
        const float side = (compact ? 96.f : 132.f) + lift * 8.f;
        const float top = r.y + r.h * .39f - side / 2;
        draw_icon("icons", tile.icon, cx - side / 2, top, side, side, focused ? 255 : 214);
        const auto lines = settings::wrap(i18n_.tr(tile.label), r.w - 32, [&](const std::string& line) {
            int width = 0;
            TTF_SizeUTF8(fg.body, line.c_str(), &width, nullptr);
            return width;
        });
        int y = r.y + r.h * 4 / 5 - (int(lines.size()) - 1) * 13;
        for (const auto& line : lines) {
            draw_text(fg.body, line, cx, y, kTextPrimary, true, true);
            y += 26;
        }
        if (focused) deko_.draw_rect(cx - 26, r.y + r.h - 12, 52, 3, 139, 214, 255, 255);
    }
    if (settings_tab_ == SettingsTab::Game) {
        const auto* host = settings_game_.host_client_id ?
            config_.find_saved_host({}, settings_game_.host_client_id) : config_.selected_host();
        if (host) {
            const auto& name = host->hostname.empty() ? host->ip : host->hostname;
            int width = 0;
            TTF_SizeUTF8(fg.body, name.c_str(), &width, nullptr);
            const int left = (kLogicalW - width - 38) / 2;
            draw_icon("icons", "desktop", left, 563, 26, 26);
            draw_text(fg.body, name, left + 38, 576, kTextPrimary, false, true);
        }
    }
    std::vector<std::pair<std::string, std::string>> actions = {{"a", i18n_.tr("act_select")}};
    btn_customize_ = {};
    if (settings_tab_ == SettingsTab::Game)
        actions.emplace_back("x", i18n_.tr("shortcut_customize"));
    draw_footer(actions, {{"b", i18n_.tr("act_back")}});
}

void AppUI::render_prompt() {
    const auto& fg = active_fonts();
    const bool update = prompt_ == Prompt::Update;
    deko_.draw_rect(0, 0, 1280, 720, 0, 0, 0, 202);
    draw_rounded_card({210, 182, 860, 358}, kCardColor, kWarnYellow, 14, 3);
    const auto title = update ? "SwitchLink " + updater_.pending_version() : "SwitchLink Bridge";
    draw_text(fg.title, title, 640, 241, kWarnYellow, true, true);
    draw_text_wrapped(fg.body, i18n_.tr(update ? "update_warning" : "bridge_alpha"),
                      252, 300, 776, 32, kTextPrimary, true);
    draw_rounded_card(kPromptCancel, kPanelColor, kBorderNormal, 10, 1);
    draw_rounded_card(kPromptConfirm, kCardFocus, kBorderFocus, 10, 2);
    draw_button_hint("b", i18n_.tr("prompt_cancel"), kPromptCancel.x + 24, kPromptCancel.y + 32);
    draw_button_hint("a", i18n_.tr(update ? "update_download" : "prompt_continue"),
                     kPromptConfirm.x + 24, kPromptConfirm.y + 32);
}

void AppUI::render_about() {
    const auto& fg = active_fonts();
    draw_text(fg.title, "SwitchLink " SWITCHLINK_VERSION, 640, 96, kTextPrimary, true, true);
    draw_text(fg.small, "Git · " SWITCHLINK_REVISION, 640, 141, kTextMuted, true, true);
    draw_rounded_card(kRepositoryButton, kCardFocus, kBorderFocus, 10, 2);
    draw_text(fg.body, kRepository, 640, 195, kTextPrimary, true, true);
    for (int i = 0; i < 2; ++i) {
        const SDL_Rect card{kRepositoryButton.x + i * 384, 236, 360, 400};
        draw_rounded_card(card, kPanelColor, kBorderNormal, 14, 2);
        draw_icon("qr", i ? "github_issues" : "tg", card.x + 16, card.y + 16, 328, 328);
        draw_text(fg.body, i ? "GitHub Issues" : "Telegram",
                  card.x + card.w / 2, card.y + card.h - 28, kTextPrimary, true, true);
    }
    draw_footer({{"a", i18n_.tr("about_repository")}}, {{"b", i18n_.tr("act_back")}});
    const auto& report = i18n_.tr("about_report");
    int width = 0;
    TTF_SizeUTF8(fg.small, report.c_str(), &width, nullptr);
    draw_icon("icons", "feedback", 620 - width / 2, 672, 30, 30);
    draw_text(fg.small, report, 660, 687, kTextMuted, true, true);
}

void AppUI::render_bridge() {
    const auto& fg = active_fonts();
    const bool pairing = settings_tab_ == SettingsTab::BridgePair;
    const auto selected = bridge_selection();
    const auto* host = selected.host;
    const bool local = host && telemetry_.routes.get(host->client_id).recent() == Route::Lan;
    const int count = current_tab_row_count();
    settings_focus_ = std::clamp(settings_focus_, 0, count - 1);
    draw_rounded_card({80, 110, 520, 490}, kPanelColor, kBorderNormal, 16, 2);
    draw_vgradient(83, 113, 514, 260, 80, 160, 255, 27, 0);
    draw_text(fg.body, i18n_.tr(pairing ? "row_host" : "bridge_linked_pc"),
              340, 163, kTextMuted, true, true);
    draw_icon("icons", host ? "desktop" : "cast-pause", 280, 205, 120, 120);
    if (selected.count > 1) {
        draw_icon("buttons", "l", kBridgePrevious.x + 20, kBridgePrevious.y + 25, 44, 44);
        draw_icon("buttons", "r", kBridgeNext.x + 20, kBridgeNext.y + 25, 44, 44);
        draw_text(fg.small, std::to_string(selected.index + 1) + " / " + std::to_string(selected.count),
                  340, 556, kTextMuted, true, true);
    }
    if (host) {
        bridge_host_id_ = host->client_id;
        const auto lines = settings::wrap(host->hostname.empty() ? host->ip : host->hostname, 436,
            [&](const std::string& name) {
                int width = 0;
                TTF_SizeUTF8(fg.body, name.c_str(), &width, nullptr);
                return width;
            });
        if (!lines.empty())
            draw_text(fg.body, lines.front() + (lines.size() > 1 ? "…" : ""), 340, 366, kTextPrimary, true, true);
        draw_text(fg.small, host->ip, 340, 404, kTextMuted, true, true);
        draw_text(fg.body, i18n_.tr(pairing_host_id_ == host->client_id ? "bridge_connecting" :
                                    pairing ? "bridge_unlinked" : "bridge_paired"),
                  340, 467, pairing ? kTextPrimary : kGoodGreen, true, true);
        draw_text(fg.small, i18n_.tr(local ? "bridge_lan_seen" : "bridge_lan_unknown"),
                  340, 507, local ? kGoodGreen : kTextMuted, true, true);
    } else {
        draw_text_wrapped(fg.body, i18n_.tr(pairing ? "bridge_first_steam" : "bridge_empty"),
                          119, 379, 442, 31, kTextMuted, true);
    }

    const char* labels[] = {pairing ? "bridge_link" : "bridge_add_pc", "bridge_test", "bridge_remove"};
    const char* icons[] = {pairing ? "cast" : "add", "network-check", "cast-pause"};
    for (int i = 0; i < count; ++i) {
        const bool focus = i == settings_focus_;
        const auto r = settings_row_rect(i);
        draw_rounded_card(r, focus ? kCardFocus : kCardColor, focus ? kBorderFocus : kBorderNormal,
                          12, focus ? 3 : 1);
        draw_icon("icons", icons[i], r.x + 20, r.y + 17, 36, 36);
        draw_text(fg.body, i18n_.tr(labels[i]), r.x + 76, r.y + 35,
                  pairing && (!local || pairing_host_id_) ? kTextMuted : kTextPrimary, false, true);
    }
    const auto* description = pairing ? (local ? "bridge_code_help" : "bridge_need_lan")
        : settings_focus_ == 1 ? "desc_bridge_test"
        : settings_focus_ == 2 ? "desc_bridge_remove" : "desc_bridge";
    draw_text_wrapped(fg.small, i18n_.tr(description), 660, 468, 530, 25, kTextMuted, true);
    std::vector<std::pair<std::string, std::string>> actions{{"a", i18n_.tr("act_select")}};
    if (selected.count > 1) {
        actions.emplace_back("l", "");
        actions.emplace_back("r", i18n_.tr("bridge_change_pc"));
    }
    draw_footer(actions, {{"b", i18n_.tr("act_back")}});
}

void AppUI::render_settings() {
    if (editor_.active()) { editor_.draw(); return; }
    const auto& fg = active_fonts();
    const bool profile_tab = settings::quality(settings_tab_);
    draw_vgradient(0.f, 0.f, 1280.f, profile_tab ? 132.f : 105.f, 0, 0, 0, 220, 0, 18);
    auto heading = settings_heading();
    int width = 0;
    auto* font = fg.body;
    TTF_SizeUTF8(font, heading.c_str(), &width, nullptr);
    if (width > 1160) {
        const auto lines = settings::wrap(heading, 1120, [&](const std::string& text) {
            int w = 0;
            TTF_SizeUTF8(font, text.c_str(), &w, nullptr);
            return w;
        });
        if (!lines.empty()) heading = lines.front() + "…";
    }
    draw_text(font, heading, 640, 33, kTextPrimary, true, true);
    if (settings_tab_ == SettingsTab::About) { render_about(); return; }
    if (settings::bridge_page(settings_tab_)) { render_bridge(); return; }
    if (settings_tab_ == SettingsTab::Language) {
        render_language_picker(false);
        return;
    }
    if (!settings::tiles(settings_tab_).empty()) {
        render_settings_tiles();
        return;
    }
    if (profile_tab) {
        draw_icon("buttons", "l", 286, 65, 32, 32, 220);
        draw_icon("buttons", "r", 962, 65, 32, 32, 220);
        for (int i = 0; i < 2; ++i) {
            const bool active = (settings_tab_ == SettingsTab::Docked) == (i == 1);
            const int cx = 490 + 300 * i;
            draw_text(fg.body, i18n_.tr(i ? "tab_docked" : "tab_handheld"), cx, 81,
                      active ? kTextPrimary : kTextMuted, true, true);
            if (active) deko_.draw_rect(cx - 100, 104, 200, 3, 120, 202, 255, 245);
        }
    }

    struct SettingRowInfo {
        std::string label;
        std::string value;
        const char* icon_cat;
        const char* icon_name;
        const char* desc_key;
    };
    std::vector<SettingRowInfo> rows;

    const UpdateStatus update_status = updater_.status();
    const int update_pct = updater_.progress_percent();
    const StreamProfile& prof = settings_profile(profile_tab ? settings_tab_ == SettingsTab::Docked
                                                           : AppConfig::is_docked_now());
    if (profile_tab) {
        const std::string res_str = AppConfig::resolution_to_string(prof.resolution) +
            " (" + std::to_string(prof.width()) + "x" + std::to_string(prof.height()) + ")";
        const char* res_ico = (prof.resolution == StreamResolution::Res1440p) ? "high-quality"
                            : ((prof.resolution == StreamResolution::Res1080p) ? "full-hd" : "hd");
        const char* fps_ico = prof.fps > 60 ? "flash" : (prof.fps == 60 ? "60fps" : "30fps");
        rows = {
            {i18n_.tr("row_preset"),      preset_display_name(prof.preset),        "icons", "display-settings", "desc_preset"},
            {i18n_.tr("row_resolution"),  res_str,                                 "icons", res_ico,            "desc_resolution"},
            {i18n_.tr("row_fps"),         std::to_string(prof.fps) + " FPS",       "icons", fps_ico,            "desc_fps"},
            {i18n_.tr("row_bitrate"),     bitrate_display_name(prof.bitrate_kbps), "icons", "wifi-3-bar",       "desc_bitrate"},
            {i18n_.tr("row_quality"),     quality_display_name(prof.host_quality), "icons", "stars",            "desc_quality"},
            {i18n_.tr("row_filter"),      filter_display_name(prof.filter),        "icons", "panorama",         "desc_filter"},
            {i18n_.tr("row_dynamic_res"), prof.dynamic_resolution ? i18n_.tr("val_on") : i18n_.tr("val_off"), "icons", "check-box", "desc_dynamic_res"}
        };
    } else if (settings_tab_ == SettingsTab::Network) {
        const char* codec_ico = config_.codec == CodecPreference::Auto ? "auto" :
                                config_.codec == CodecPreference::HEVC ? "hevc" : "check";
        const auto* host = config_.selected_host();
        const std::string mac = host && !host->wake_mac.empty() ? host->wake_mac : "—";
        rows = {
            {i18n_.tr("row_codec"),       AppConfig::codec_to_string(config_.codec), "icons", codec_ico, "desc_codec"},
            {i18n_.tr("row_launch_mode"), config_.launch_mode == StreamLaunchMode::Desktop ? i18n_.tr("val_desktop") : i18n_.tr("val_big_picture"), "icons", "desktop", "desc_launch_mode"},
            {i18n_.tr("row_fec"),         config_.fec_enabled ? i18n_.tr("val_on") : i18n_.tr("val_off"), "icons", "fix", "desc_fec"},
            {i18n_.tr("row_net_test"),    i18n_.tr("act_select"), "icons", "network-check", "desc_net_test"},
            {i18n_.tr("row_auto_reconnect"), config_.auto_reconnect ? i18n_.tr("val_on") : i18n_.tr("val_off"),
             "icons", "reconnect", "desc_auto_reconnect"},
            {i18n_.tr("row_wake_mac"), mac, "icons", "off", "desc_wake_mac"},
            {"Bridge", i18n_.tr("act_select"), "icons", "cast", "desc_bridge"}
        };
    } else if (settings_tab_ == SettingsTab::Volume) {
        rows = {
            {i18n_.tr("row_ui_volume"), std::to_string(config_.ui_sound_volume) + "%", "icons", "sound", "desc_ui_volume"},
            {i18n_.tr("stream_volume"), std::to_string(config_.stream_volume) + "%", "icons", "cast-pause", "desc_stream_volume"}
        };
    } else if (settings_tab_ == SettingsTab::Controls) {
        rows = {
            {i18n_.tr("row_overlay"),     config_.overlay_enabled ? i18n_.tr("val_on") : i18n_.tr("val_off"), "icons", "overlay", "desc_overlay"},
            {i18n_.tr("row_low_lat_vid"), config_.low_latency_video ? i18n_.tr("val_low_lat") : i18n_.tr("val_standard"), "icons", "clock-loader", "desc_low_lat_vid"},
            {i18n_.tr("row_low_lat_aud"), config_.low_latency_audio ? i18n_.tr("val_minimal") : i18n_.tr("val_standard"), "icons", "box", "desc_low_lat_aud"},
            {i18n_.tr("row_fast_input"),  config_.fast_vsync_input ? i18n_.tr("val_fast_125") : i18n_.tr("val_standard"), "icons", "controller", "desc_fast_input"},
            {i18n_.tr("row_touch_input"), config_.touch_input_enabled ? i18n_.tr("val_on") : i18n_.tr("val_off"), "icons", "touch", "desc_touch_input"},
            {i18n_.tr("row_left_deadzone"), std::to_string(config_.left_stick_deadzone) + "%", "buttons", "stick_l", "desc_deadzone"},
            {i18n_.tr("row_right_deadzone"), std::to_string(config_.right_stick_deadzone) + "%", "buttons", "stick_r", "desc_deadzone"},
        };
    } else if (settings_tab_ == SettingsTab::Logs) {
        rows = {{i18n_.tr("row_clear_log"), log_clear_status_, "icons", "delete", "desc_clear_log"}};
    } else {
        const char* update_key = "act_select";
        switch (update_status) {
            case UpdateStatus::Idle: break;
            case UpdateStatus::AwaitingConfirmation: update_key = "update_download"; break;
            case UpdateStatus::Checking: update_key = "update_checking"; break;
            case UpdateStatus::Downloading: update_key = "update_downloading"; break;
            case UpdateStatus::Current: update_key = "update_current"; break;
            case UpdateStatus::Installed: update_key = "update_restart"; break;
            case UpdateStatus::Failed: update_key = "update_failed"; break;
        }
        std::string update_val = i18n_.tr(update_key);
        if (update_status == UpdateStatus::Downloading && update_pct >= 0) {
            update_val += " " + std::to_string(update_pct) + "%";
        }
        rows = {{i18n_.tr("row_update"), update_val, "icons", "update", "desc_update"}};
    }

    const int n = static_cast<int>(rows.size());
    settings_focus_ = std::clamp(settings_focus_, 0, std::max(0, n - 1));
    for (int i = 0; i < n; ++i) {
        const bool focused = (settings_focus_ == i);
        SDL_Rect r = settings_row_rect(i);
        draw_rounded_card(r, focused ? SDL_Color{34, 56, 94, 245} : SDL_Color{18, 26, 42, 220},
                          focused ? kBorderFocus : SDL_Color{50, 70, 102, 160}, 10, focused ? 2 : 1);
        if (focused) {
            deko_.draw_rect(static_cast<float>(r.x), static_cast<float>(r.y + 6), 4.0f, static_cast<float>(r.h - 12), 110, 198, 255, 255);
        }
        if (settings_tab_ == SettingsTab::Volume) {
            const int volume = i == 0 ? config_.ui_sound_volume : config_.stream_volume;
            const int bar = (r.w - 40) * volume / 100;
            deko_.draw_rect(r.x + 20, r.y + 75, r.w - 40, 7, 56, 78, 112, 255);
            if (bar) deko_.draw_rect(r.x + 20, r.y + 75, bar, 7, 76, 155, 255, 255);
            deko_.draw_rect(r.x + 15 + bar, r.y + 69, 10, 19, 210, 232, 255, 255);
            r.h = 62;
        }
        draw_icon(rows[i].icon_cat, rows[i].icon_name, r.x + 16.0f, r.y + (r.h - 28.0f) * 0.5f, 28.0f, 28.0f);
        draw_text(fg.body, rows[i].label, r.x + 56, r.y + r.h / 2, kTextPrimary, false, true);

        SDL_Rect pill{r.x + r.w - 268, r.y + 7, 254, r.h - 14};
        draw_rect(pill, focused ? SDL_Color{22, 38, 66, 250} : SDL_Color{12, 18, 30, 210},
                  focused ? kAccentHover : SDL_Color{52, 72, 104, 150}, 1);
        const bool is_update_row = settings_tab_ == SettingsTab::Update;
        const bool update_busy = is_update_row &&
            (update_status == UpdateStatus::Checking || update_status == UpdateStatus::Downloading);
        if (update_busy) {
            const float inner_x = static_cast<float>(pill.x + 2);
            const float inner_y = static_cast<float>(pill.y + 2);
            const float inner_w = static_cast<float>(pill.w - 4);
            const float inner_h = static_cast<float>(pill.h - 4);
            if (update_status == UpdateStatus::Downloading && update_pct >= 0) {
                const float fill_w = inner_w * (static_cast<float>(std::clamp(update_pct, 0, 100)) / 100.0f);
                if (fill_w >= 1.0f) {
                    deko_.draw_rect(inner_x, inner_y, fill_w, inner_h, 46, 124, 246, 135);
                }
            } else {
                const float seg_w = inner_w * 0.28f;
                const float phase = std::fmod(static_cast<float>(SDL_GetTicks64() % 1600ULL) / 800.0f, 2.0f);
                const float t = (phase <= 1.0f) ? phase : (2.0f - phase);
                deko_.draw_rect(inner_x + (inner_w - seg_w) * t, inner_y, seg_w, inner_h, 46, 124, 246, 110);
            }
        }
        draw_text(fg.small, rows[i].value, pill.x + pill.w / 2, pill.y + pill.h / 2,
                  update_busy ? kTextPrimary : (focused ? kGoodGreen : kTextMuted), true, true);
    }

    // Right Column: Inspector Card showing the focused setting's dedicated icon & description
    SDL_Rect insp{800, 102, 424, 520};
    draw_rounded_card(insp, SDL_Color{16, 24, 40, 236}, kBorderNormal, 14, 2);
    const auto& cur = rows[static_cast<size_t>(settings_focus_)];
    deko_.draw_rect(static_cast<float>(insp.x + insp.w / 2 - 52), static_cast<float>(insp.y + 24), 104.0f, 104.0f, 70, 150, 255, 22);
    draw_icon(cur.icon_cat, cur.icon_name, insp.x + (insp.w - 84.0f) * 0.5f, insp.y + 34.0f, 84.0f, 84.0f);

    draw_text_wrapped(fg.body, cur.label, insp.x + 24, insp.y + 136, insp.w - 48, 26, kTextPrimary, true);
    draw_text(fg.small, cur.value, insp.x + insp.w / 2, insp.y + 188, kGoodGreen, true, true);

    deko_.draw_rect(static_cast<float>(insp.x + 28), static_cast<float>(insp.y + 214),
                    static_cast<float>(insp.w - 56), 1.0f, 70, 100, 148, 140);

    const auto measure = [&](const std::string& text) {
        int w = 0;
        TTF_SizeUTF8(fg.small, text.c_str(), &w, nullptr);
        return w;
    };
    const char* warning = profile_tab ? settings::warning_key(prof, cur.desc_key) : nullptr;
    const auto description = settings::wrap(i18n_.tr(cur.desc_key), insp.w - 52, measure);
    const auto notice = warning ? settings::wrap(i18n_.tr(warning), insp.w - 76, measure)
                                : std::vector<std::string>{};
    const bool show_sticks = controller_ && settings_tab_ == SettingsTab::Controls &&
                             (settings_focus_ == 5 || settings_focus_ == 6);
    const bool show_update_bar = settings_tab_ == SettingsTab::Update &&
                                 (update_status == UpdateStatus::Checking ||
                                  update_status == UpdateStatus::Downloading ||
                                  update_status == UpdateStatus::Installed);
    int y = insp.y + 230;
    const int bottom = insp.y + insp.h - (show_sticks ? 122 : (show_update_bar ? 84 : 16));
    const int lines = std::max(1, static_cast<int>(description.size() + notice.size()));
    const int step = std::clamp((bottom - y - (warning ? 32 : 0)) / lines, 20, 25);
    for (const auto& line : description) {
        draw_text(fg.small, line, insp.x + 26, y, SDL_Color{198, 214, 240, 245});
        y += step;
    }
    if (!notice.empty()) {
        const SDL_Rect box{insp.x + 18, y + 12, insp.w - 36, static_cast<int>(notice.size()) * step + 20};
        draw_rounded_card(box, SDL_Color{55, 42, 24, 244}, SDL_Color{155, 113, 48, 235}, 9, 1);
        draw_text(fg.body, "*", box.x + 11, box.y + 10, kWarnYellow);
        y = box.y + 10;
        for (const auto& line : notice) {
            draw_text(fg.small, line, box.x + 26, y, kWarnYellow);
            y += step;
        }
    }

    if (show_sticks) {
        const SDL_Rect sum_box{insp.x + 20, insp.y + insp.h - 112, insp.w - 40, 92};
        draw_rect(sum_box, SDL_Color{10, 16, 28, 230}, SDL_Color{58, 84, 124, 170}, 1);
        const bool left = settings_focus_ == 5;
        const int zone = left ? config_.left_stick_deadzone : config_.right_stick_deadzone;
        const auto x = SDL_GameControllerGetAxis(controller_, left ? SDL_CONTROLLER_AXIS_LEFTX : SDL_CONTROLLER_AXIS_RIGHTX);
        const auto y = SDL_GameControllerGetAxis(controller_, left ? SDL_CONTROLLER_AXIS_LEFTY : SDL_CONTROLLER_AXIS_RIGHTY);
        const auto filtered = apply_stick_deadzone(x, y, zone);
        auto draw_level = [&](int row, const std::string& label, int vx, int vy, SDL_Color color) {
            const float level = static_cast<float>(std::min(1.0, std::hypot(vx, vy) / 32767.0));
            const int cy = sum_box.y + 26 + row * 40;
            draw_text(fg.small, label, sum_box.x + 14, cy, kTextPrimary, false, true);
            deko_.draw_rect(sum_box.x + 116, cy - 5, 184, 10, 45, 65, 96, 255);
            if (level > 0) deko_.draw_rect(sum_box.x + 116, cy - 5, 184 * level, 10, color.r, color.g, color.b, 255);
            draw_text(fg.small, std::to_string(std::lround(level * 100)) + "%", sum_box.x + 340, cy, color, true, true);
        };
        draw_level(0, i18n_.tr("stick_input"), x, y, kTextPrimary);
        draw_level(1, "Steam", filtered[0], filtered[1], kGoodGreen);
    }
    if (show_update_bar) {
        const SDL_Rect prog_box{insp.x + 20, insp.y + insp.h - 68, insp.w - 40, 48};
        draw_rect(prog_box, SDL_Color{10, 16, 28, 230}, SDL_Color{58, 84, 124, 170}, 1);
        const float track_x = static_cast<float>(prog_box.x + 16);
        const float track_y = static_cast<float>(prog_box.y + 18);
        const float track_w = static_cast<float>(prog_box.w - 32);
        const float track_h = 12.0f;
        deko_.draw_rect(track_x, track_y, track_w, track_h, 34, 50, 78, 255);
        if (update_status == UpdateStatus::Installed) {
            deko_.draw_rect(track_x, track_y, track_w, track_h, kGoodGreen.r, kGoodGreen.g, kGoodGreen.b, 255);
        } else if (update_status == UpdateStatus::Downloading && update_pct >= 0) {
            const float fill_w = track_w * (static_cast<float>(std::clamp(update_pct, 0, 100)) / 100.0f);
            if (fill_w >= 1.0f) {
                deko_.draw_rect(track_x, track_y, fill_w, track_h, kAccentHover.r, kAccentHover.g, kAccentHover.b, 255);
                deko_.draw_rect(track_x, track_y, fill_w, 3.0f, 180, 225, 255, 220);
            }
        } else {
            const float seg_w = track_w * 0.28f;
            const float phase = std::fmod(static_cast<float>(SDL_GetTicks64() % 1600ULL) / 800.0f, 2.0f);
            const float t = (phase <= 1.0f) ? phase : (2.0f - phase);
            const float sx = track_x + (track_w - seg_w) * t;
            deko_.draw_rect(sx, track_y, seg_w, track_h, kAccentHover.r, kAccentHover.g, kAccentHover.b, 240);
            deko_.draw_rect(sx, track_y, seg_w, 3.0f, 180, 225, 255, 200);
        }
    }
    std::vector<std::pair<std::string, std::string>> right = {{"b", i18n_.tr("act_back")}};
    if (game_profile_draft_.game_id) right.emplace_back("y", i18n_.tr("act_reset_game_profile"));
    if (settings_tab_ == SettingsTab::Volume)
        draw_footer({{"dpad_left", ""}, {"dpad_right", "1%"}, {"l", ""}, {"r", "5%"}}, right);
    else if (settings_tab_ == SettingsTab::Logs || settings_tab_ == SettingsTab::Update)
        draw_footer({{"a", i18n_.tr("act_select")}}, right);
    else
        draw_footer({{"a", i18n_.tr("act_select")}, {"dpad_left", ""}, {"dpad_right", i18n_.tr("act_change")}},
                    right, profile_tab || settings_tab_ == SettingsTab::Network ? &prof : nullptr);
}

void AppUI::render_network_test() {
    const auto& fg = active_fonts();
    const NetTestStats nt = telemetry_.net_test_snapshot();

    draw_vgradient(0.0f, 0.0f, 1280.0f, 88.0f, 0, 0, 0, 220, 0, 16);
    draw_text(fg.title, nt.finished ? i18n_.tr("net_title_done") : i18n_.tr("net_title_running"),
              56, 36, kTextPrimary, false, true);

    const double ratio = std::clamp(nt.elapsed_sec / std::max(1.0, nt.duration_sec), 0.0, 1.0);
    {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(1) << nt.elapsed_sec << " / " << nt.duration_sec << " s  ("
            << static_cast<int>(ratio * 100.0 + 0.5) << "%)";
        const std::string tstr = oss.str();
        int tw = 0, th = 0;
        if (fg.body) TTF_SizeUTF8(fg.body, tstr.c_str(), &tw, &th);
        draw_text(fg.body, tstr, 1224 - tw, 36, nt.finished ? kGoodGreen : kBorderFocus, false, true);
    }
    deko_.draw_rect(56.0f, 68.0f, 1168.0f, 6.0f, 24, 36, 58, 230);
    const float fill_w = static_cast<float>(1168.0 * ratio);
    if (fill_w > 1.0f) {
        deko_.draw_rect(56.0f, 68.0f, fill_w, 6.0f,
                        nt.finished ? kGoodGreen.r : 76,
                        nt.finished ? kGoodGreen.g : 175,
                        nt.finished ? kGoodGreen.b : 255, 255);
    }

    // Top Left: Wider Hero Speed & Metrics Card (width 520px)
    SDL_Rect hero{56, 92, 520, 268};
    draw_rounded_card(hero, SDL_Color{18, 28, 46, 238}, kBorderFocus, 14, 2);
    draw_icon("icons", nt.sustained_mbps >= 22.0 ? "wifi-4-bar" : "network-check",
              hero.x + 22.0f, hero.y + 18.0f, 52.0f, 52.0f);
    draw_text(fg.small, i18n_.tr("net_sustained_bw"), hero.x + 86, hero.y + 28, kTextMuted, false, true);
    {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(1) << nt.sustained_mbps << " " << i18n_.tr("unit_mbps");
        draw_text(fg.title, oss.str(), hero.x + 86, hero.y + 62, kGoodGreen, false, true);
    }

    auto draw_pill_metric_r = [&](int row, const std::string& lbl, const std::string& val, SDL_Color vc) {
        SDL_Rect pr{hero.x + 18, hero.y + 98 + row * 52, hero.w - 36, 44};
        draw_rect(pr, SDL_Color{11, 17, 29, 225}, SDL_Color{50, 72, 108, 160}, 1);
        draw_text(fg.small, lbl, pr.x + 14, pr.y + pr.h / 2, kTextMuted, false, true);
        int tw = 0, th = 0;
        if (fg.small) TTF_SizeUTF8(fg.small, val.c_str(), &tw, &th);
        draw_text(fg.small, val, pr.x + pr.w - 14 - tw, pr.y + pr.h / 2, vc, false, true);
    };
    {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(1) << nt.avg_mbps << " / " << nt.peak_mbps << " " << i18n_.tr("unit_mbps");
        draw_pill_metric_r(0, i18n_.tr("net_avg_peak_bw"), oss.str(), kTextPrimary);
    }
    {
        std::ostringstream oss;
        if (nt.ping_avg_ms > 0.0)
            oss << std::fixed << std::setprecision(1) << nt.ping_avg_ms << " " << i18n_.tr("unit_ms");
        else oss << "—";
        draw_pill_metric_r(1, i18n_.tr("net_rtt_ping"), oss.str(), kTextPrimary);
    }
    {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(1) << nt.jitter_ms << " " << i18n_.tr("unit_ms") << " · " << nt.tcp_probe_failure_pct << "%";
        draw_pill_metric_r(2, i18n_.tr("net_jitter_tcp"), oss.str(),
                           (nt.jitter_ms < 12.0 && nt.tcp_probe_failure_pct < 1.0) ? kGoodGreen : kWarnYellow);
    }

    // Top Right: Narrower Histogram Card (x=596, width=628px)
    SDL_Rect chart{596, 92, 628, 268};
    draw_rounded_card(chart, SDL_Color{14, 22, 36, 238}, kBorderNormal, 14, 2);
    for (int g = 1; g <= 3; ++g) {
        const float gy = static_cast<float>(chart.y + chart.h - 24 - g * 58);
        deko_.draw_rect(static_cast<float>(chart.x + 18), gy, static_cast<float>(chart.w - 36), 1.0f, 55, 80, 120, 75);
    }

    const double scale_max = std::max(50.0, nt.peak_mbps * 1.15);
    const int total_slots = (nt.finished && nt.buckets_filled > 0) ? nt.buckets_filled : NetTestStats::kBucketCount;
    const int bar_step = (chart.w - 36) / std::max(1, total_slots);
    const int bar_w = std::max(8, bar_step - 6);
    for (int i = 0; i < total_slots; ++i) {
        const int bx = chart.x + 20 + i * bar_step;
        if (i < nt.buckets_filled) {
            const double val = nt.buckets_mbps[i];
            const int bh = std::clamp(static_cast<int>((val / scale_max) * (chart.h - 44)), 6, chart.h - 40);
            const int by = chart.y + chart.h - 18 - bh;
            const bool dip = (i > 0 && nt.buckets_mbps[i - 1] > 15.0 && val < nt.buckets_mbps[i - 1] * 0.78);
            const SDL_Color bcol = dip ? kWarnYellow : ((val >= 25.0) ? SDL_Color{56, 198, 126, 225} : kAccentColor);
            deko_.draw_rect(static_cast<float>(bx), static_cast<float>(by), static_cast<float>(bar_w), static_cast<float>(bh),
                            bcol.r, bcol.g, bcol.b, bcol.a);
            deko_.draw_rect(static_cast<float>(bx), static_cast<float>(by), static_cast<float>(bar_w), 4.0f, 200, 245, 255, 250);
        } else {
            deko_.draw_rect(static_cast<float>(bx), static_cast<float>(chart.y + chart.h - 22), static_cast<float>(bar_w), 4.0f, 34, 50, 78, 180);
        }
    }
    if (nt.buckets_filled == 0 && !nt.finished) {
        const auto stats = telemetry_.snapshot();
        const auto live_status = stats.route == Route::Unknown ? stats.status_text :
                                 route_label(stats) + " · " + stats.status_text;
        SDL_Rect pin_banner{chart.x + 28, chart.y + 76, chart.w - 56, 110};
        draw_rounded_card(pin_banner, SDL_Color{24, 38, 64, 248}, kWarnYellow, 12, 2);
        draw_text_wrapped(fg.body, live_status, pin_banner.x + 20, pin_banner.y + 38, pin_banner.w - 40, 28, kWarnYellow, true);
    }

    auto draw_rec_card = [&](int x, const std::string& title, ProfilePreset pres, StreamResolution res, int fps, int kbps, const char* res_ico) {
        SDL_Rect rc{x, 376, 572, 188};
        draw_rounded_card(rc, SDL_Color{18, 28, 46, 236}, nt.finished ? kBorderFocus : kBorderNormal, 14, 2);
        draw_icon("icons", res_ico, rc.x + 22.0f, rc.y + 22.0f, 48.0f, 48.0f);
        draw_text(fg.small, title, rc.x + 84, rc.y + 32, kTextMuted, false, true);
        if (nt.finished) {
            draw_text(fg.title, preset_display_name(pres), rc.x + 84, rc.y + 66, kGoodGreen, false, true);
            SDL_Rect b1{rc.x + 22, rc.y + 114, 252, 52};
            SDL_Rect b2{rc.x + 294, rc.y + 114, 256, 52};
            draw_rect(b1, SDL_Color{11, 18, 32, 230}, SDL_Color{56, 84, 126, 170}, 1);
            draw_rect(b2, SDL_Color{11, 18, 32, 230}, SDL_Color{56, 84, 126, 170}, 1);
            draw_icon("icons", fps == 60 ? "60fps" : "30fps", b1.x + 14.0f, b1.y + 10.0f, 32.0f, 32.0f);
            draw_text(fg.body, AppConfig::resolution_to_string(res) + " · " + std::to_string(fps) + " FPS",
                      b1.x + 56, b1.y + b1.h / 2, kTextPrimary, false, true);
            draw_icon("icons", "hevc", b2.x + 14.0f, b2.y + 10.0f, 32.0f, 32.0f);
            draw_text(fg.body, std::to_string(std::min(50, kbps / 1000)) + " " + i18n_.tr("unit_mbps"),
                      b2.x + 56, b2.y + b2.h / 2, kGoodGreen, false, true);
        } else {
            draw_text(fg.body, "...", rc.x + 84, rc.y + 72, kTextMuted, false, true);
        }
    };

    draw_rec_card(56,  i18n_.tr("net_rec_handheld"), nt.rec_handheld_preset, nt.rec_handheld_res, nt.rec_handheld_fps, nt.rec_handheld_bitrate_kbps, "hd");
    draw_rec_card(652, i18n_.tr("net_rec_docked"),   nt.rec_docked_preset,   nt.rec_docked_res,   nt.rec_docked_fps,   nt.rec_docked_bitrate_kbps,   "full-hd");

    if (nt.finished) {
        const std::string lbl[3] = {
            net_rec_applied_ ? i18n_.tr("btn_applied") : i18n_.tr("btn_apply_rec"),
            i18n_.tr("btn_connect_pc"),
            i18n_.tr("btn_retest")
        };
        const char* b_ico[3] = {"a", "x", "y"};
        for (int b = 0; b < 3; ++b) {
            const bool foc = (net_result_focus_ == b);
            SDL_Rect br{56 + b * 400, 580, 368, 52};
            const SDL_Color fill = (b == 1 && foc) ? kGoodGreen : (foc ? kAccentColor : kPanelColor);
            draw_rounded_card(br, fill, foc ? kBorderFocus : kBorderNormal, 10, foc ? 3 : 1);
            draw_icon("buttons", b_ico[b], br.x + 20.0f, br.y + 12.0f, 28.0f, 28.0f);
            draw_text(fg.body, lbl[b], br.x + br.w / 2 + 14, br.y + br.h / 2,
                      (b == 1 && foc) ? SDL_Color{12, 22, 16, 255} : kTextPrimary, true, true);
        }
    }
    draw_footer({{"b", i18n_.tr("act_back")}}, {});
}

bool AppUI::poll_stream_sdl_events() {
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_QUIT) return false;
        if (ev.type == SDL_CONTROLLERDEVICEADDED && !controller_ && SDL_IsGameController(ev.cdevice.which)) {
            controller_ = SDL_GameControllerOpen(ev.cdevice.which);
        } else if (ev.type == SDL_CONTROLLERDEVICEREMOVED && controller_ && ev.cdevice.which == controller_instance_id()) {
            SDL_GameControllerClose(controller_);
            controller_ = nullptr;
        }
        const bool lr_held = controller_ &&
            SDL_GameControllerGetButton(controller_, SDL_CONTROLLER_BUTTON_LEFTSHOULDER) &&
            SDL_GameControllerGetButton(controller_, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
        if (ev.type == SDL_CONTROLLERBUTTONDOWN) {
            if (lr_held && ev.cbutton.button == SDL_CONTROLLER_BUTTON_START) {
                side_menu_open_ = !side_menu_open_;
                sounds_.play(side_menu_open_ ? UiSfx::Notify : UiSfx::Back);
                if (side_menu_open_) { side_menu_focus_ = 0; if (on_focus_lost_) on_focus_lost_(); }
                else config_.save(Platform::config_path());
                continue;
            }
            if (side_menu_open_) { handle_side_menu_action(ev.cbutton.button); continue; }
            if (lr_held && ev.cbutton.button == SDL_CONTROLLER_BUTTON_BACK) {
                if (on_guide_pulse_) on_guide_pulse_();
                continue;
            }
            if (!telemetry_.snapshot().streaming && ev.cbutton.button == SDL_CONTROLLER_BUTTON_B) {
                handle_action_back();
                continue;
            }
        }
        if (!side_menu_open_ && on_sdl_event_) {
            if (lr_held && (ev.type == SDL_CONTROLLERBUTTONDOWN || ev.type == SDL_CONTROLLERBUTTONUP) &&
                (ev.cbutton.button == SDL_CONTROLLER_BUTTON_BACK || ev.cbutton.button == SDL_CONTROLLER_BUTTON_START)) {
                continue;
            }
            on_sdl_event_(ev);
        }
    }
    return true;
}

bool AppUI::render_streaming() {
    late_latch_wait_ms_ = 0.0;
    auto pull_fresh = [&]() -> bool {
        if (!on_consume_frame_) return false;
        DecodedFrameNV12 fresh;
        if (on_consume_frame_(fresh)) {
            upload_video_frame(fresh);
            fresh.release_hw_frame();
            return true;
        }
        return false;
    };
    bool had_fresh_frame = pull_fresh();
    if (!had_fresh_frame && !side_menu_open_ && (has_video_frame_ || has_side_frame_) && on_wait_frame_) {
        const uint64_t ll_t0 = armGetSystemTick();
        const double render_reserve_ms = std::max(2.0, render_cpu_ms_) + std::max(1.0, deko_.last_gpu_ms()) + 2.0;
        double deadline_ms = std::clamp(kRefreshMs - render_reserve_ms, 0.0, 10.0);
        double frame_interval_ms = decoded_interval_ms_;
        const auto stream_stats = telemetry_.snapshot();
        if (stream_stats.requested_fps > 60) {
            // Presentation samples are limited by the 60 Hz display. At
            // higher stream rates use the actual decoder cadence for the
            // late-latch decision, otherwise 90 FPS can look like alternating
            // 11/22 ms gaps even while fresh frames arrive every 11 ms.
            const double fps = stream_stats.fps > 0.0 ? stream_stats.fps :
                (stream_stats.target_fps > 0.0 ? stream_stats.target_fps : stream_stats.requested_fps);
            frame_interval_ms = 1000.0 / fps;
        }
        if (frame_interval_ms > 0.0 && last_decoded_tick_ != 0) {
            const double next_frame_ms = frame_interval_ms - elapsed_ms(last_decoded_tick_, ll_t0);
            if (next_frame_ms > deadline_ms + 1.0) deadline_ms = 0.0;
        }
        while (true) {
            const double waited = static_cast<double>(armTicksToNs(armGetSystemTick() - ll_t0)) / 1000000.0;
            const int wait_ms = std::min(3, static_cast<int>(deadline_ms - waited));
            if (wait_ms <= 0) break;
            if (on_wait_frame_(wait_ms)) {
                had_fresh_frame = pull_fresh();
                break;
            }
            if (config_.fast_vsync_input && was_in_focus_) {
                if (!poll_stream_sdl_events()) return false;
                if (screen_ == UiScreen::Streaming && !side_menu_open_ && on_fast_input_) on_fast_input_();
            }
            if (screen_ != UiScreen::Streaming || side_menu_open_) break;
        }
        late_latch_wait_ms_ = static_cast<double>(armTicksToNs(armGetSystemTick() - ll_t0)) / 1000000.0;
    }
    if (screen_ != UiScreen::Streaming) return true;
    if (!had_fresh_frame) pull_fresh();
    render_start_tick_ = armGetSystemTick();
    const int filter_mode = static_cast<int>(stream_profile().filter);
    auto draw_frame = [&](const DecodedFrameNV12& frame, bool pending, bool align_left) {
        if (pending && on_frame_upload_) on_frame_upload_(frame.steam_frame_id, false);
        const bool drawn = deko_.draw_video(frame, filter_mode, align_left);
        if (pending && drawn && on_frame_upload_) on_frame_upload_(frame.steam_frame_id, true);
        return pending && drawn;
    };
    if ((has_video_frame_ && current_video_frame_.hw_frame) ||
        (has_side_frame_ && side_video_frame_.hw_frame)) {
        if (has_video_frame_ && current_video_frame_.hw_frame) {
            current_frame_submitted_ = draw_frame(current_video_frame_, current_frame_pending_, false);
        }
        if (has_side_frame_ && side_video_frame_.hw_frame) {
            deko_.draw_rect(0.0f, 0.0f, 1280.0f, 720.0f, 0, 0, 0, 110);
            side_frame_submitted_ = draw_frame(side_video_frame_, side_frame_pending_, true);
        }
    } else {
        update_and_draw_background(0.016f);
        const auto& fg = active_fonts();
        const auto stats = telemetry_.snapshot();
        draw_text(fg.body, stats.status_text, kLogicalW / 2, kLogicalH / 2 - 20, kTextPrimary, true, true);
        if (stats.route != Route::Unknown)
            draw_text(fg.small, route_label(stats), kLogicalW / 2, kLogicalH / 2 + 28, kAccentHover, true, true);
        draw_footer({{"b", i18n_.tr("act_back")}}, {});
    }

    if (config_.overlay_enabled) {
        render_overlay(telemetry_.snapshot());
    }
    if (side_menu_open_) {
        render_side_menu();
    }
    return true;
}

void AppUI::render_overlay(const StreamStats& stats) {
    static uint64_t last_frame_tick = 0;
    static double smooth_c0_pct = 8.0;
    static uint64_t last_ui_stat_tick = 0;
    static double disp_gpu_ms = 0.0;
    static double disp_c0_pct = 8.0;
    static uint32_t disp_vram_mb = 0;

    const uint64_t now_tick = armGetSystemTick();
    if (last_frame_tick != 0) {
        const double frame_ms = static_cast<double>(armTicksToNs(now_tick - last_frame_tick)) / 1000000.0;
        if (frame_ms > 1.0 && frame_ms < 100.0) {
            const double busy_ms = std::max(0.1, frame_ms - deko_.last_vsync_wait_ms() - late_latch_wait_ms_);
            smooth_c0_pct = smooth_c0_pct * 0.85 + std::min(100.0, (busy_ms / frame_ms) * 100.0) * 0.15;
        }
    }
    last_frame_tick = now_tick;

    if (last_ui_stat_tick == 0 || armTicksToNs(now_tick - last_ui_stat_tick) >= 500000000ULL) {
        last_ui_stat_tick = now_tick;
        disp_gpu_ms = deko_.last_gpu_ms();
        disp_c0_pct = smooth_c0_pct;
        disp_vram_mb = deko_.vram_used_mb();
    }

    const auto& fg = active_fonts();
    constexpr int kLineStep = 24;
    const bool high_rate = stats.requested_fps > 60;
    const int kLineCount = high_rate ? 15 : 14;
    SDL_Rect box{18, 18, 480, 16 + kLineCount * kLineStep};
    draw_rounded_card(box, SDL_Color{10, 14, 24, 210}, SDL_Color{90, 130, 200, 200}, 10, 2);

    const SDL_Color wire_color = (stats.wire_codec == WireCodec::HEVC) ? kGoodGreen : kWarnYellow;
    const int x = box.x + 14;
    int y = box.y + 8;

    draw_text(fg.small, "SwitchLink deko3d (" + filter_display_name(stream_profile().filter) + ")", x, y, kTextPrimary); y += kLineStep;
    if (stats.route != Route::Unknown) {
        draw_text(fg.small, route_label(stats), x, y, via_bridge(stats.route) ? kAccentHover : kGoodGreen);
        y += kLineStep;
    }
    draw_text(fg.small, i18n_.tr("ov_stream") + NalInspector::wire_codec_name(stats.wire_codec) + " (" + AppConfig::codec_to_string(stats.requested_codec) + ")", x, y, wire_color); y += kLineStep;
    { std::ostringstream oss; oss << i18n_.tr("ov_video") << stats.width << "x" << stats.height << " @ " << std::fixed << std::setprecision(1) << presentation_fps_ << " FPS (" << stats.fps << " dec.)"; draw_text(fg.small, oss.str(), x, y, kTextPrimary); } y += kLineStep;
    { std::ostringstream oss; oss << i18n_.tr("ov_bitrate") << std::fixed << std::setprecision(1) << stats.bitrate_mbps << " " << i18n_.tr("unit_mbps"); draw_text(fg.small, oss.str(), x, y, kTextPrimary); } y += kLineStep;
    {
        std::ostringstream oss;
        oss << i18n_.tr("ov_client_latency");
        if (submit_p95_ms_ >= 0.0) {
            oss << std::fixed << std::setprecision(2) << queue_p95_ms_ << " / " << std::setprecision(1) << submit_p95_ms_ << " " << i18n_.tr("unit_ms");
        } else {
            oss << "—";
        }
        draw_text(fg.small, oss.str(), x, y, kTextPrimary);
    }
    y += kLineStep;
    { const int pct = std::min(100, static_cast<int>((stats.decode_ms * (stats.target_fps > 0.0 ? stats.target_fps : stats.requested_fps)) / 10.0 + 0.5)); std::ostringstream oss; oss << i18n_.tr("ov_nvdec") << std::fixed << std::setprecision(2) << stats.decode_ms << " " << i18n_.tr("unit_ms") << " (" << pct << "%)"; draw_text(fg.small, oss.str(), x, y, kTextPrimary); } y += kLineStep;
    { const int pct = std::min(100, static_cast<int>((disp_gpu_ms / 16.667) * 100.0 + 0.5)); std::ostringstream oss; oss << i18n_.tr("ov_gpu") << std::fixed << std::setprecision(2) << disp_gpu_ms << " " << i18n_.tr("unit_ms") << " (" << pct << "%)"; draw_text(fg.small, oss.str(), x, y, kTextPrimary); } y += kLineStep;
    { std::ostringstream oss; oss << i18n_.tr("ov_core0") << static_cast<int>(disp_c0_pct + 0.5) << "%"; draw_text(fg.small, oss.str(), x, y, kTextPrimary); } y += kLineStep;
    { std::ostringstream oss; oss << i18n_.tr("ov_core1") << static_cast<int>(stats.cpu_core1_pct + 0.5) << "%"; draw_text(fg.small, oss.str(), x, y, kTextPrimary); } y += kLineStep;
    { std::ostringstream oss; oss << i18n_.tr("ov_core2") << static_cast<int>(stats.cpu_core2_pct + 0.5) << "%"; draw_text(fg.small, oss.str(), x, y, kTextPrimary); } y += kLineStep;
    { std::ostringstream oss; oss << i18n_.tr("ov_ram") << stats.ram_used_mb << " / " << stats.ram_total_mb << " " << i18n_.tr("unit_mb"); draw_text(fg.small, oss.str(), x, y, kTextMuted); } y += kLineStep;
    { std::ostringstream oss; oss << i18n_.tr("ov_vram") << disp_vram_mb << " " << i18n_.tr("unit_mb"); draw_text(fg.small, oss.str(), x, y, kTextMuted); } y += kLineStep;
    {
        std::ostringstream oss;
        oss << i18n_.tr("ov_queue") << stats.decode_queue_depth;
        if (stats.decode_queue_capacity > 0) oss << "/" << stats.decode_queue_capacity;
        oss << " | " << i18n_.tr("ov_audio") << stats.audio_buffer_ms << " " << i18n_.tr("unit_ms")
            << " | " << i18n_.tr("ov_drops") << stats.frames_dropped;
        draw_text(fg.small, oss.str(), x, y, kTextMuted);
    }
    if (high_rate) {
        y += kLineStep;
        std::ostringstream oss;
        oss << i18n_.tr("ov_target_fps");
        if (stats.target_fps > 0.0) oss << std::fixed << std::setprecision(0) << stats.target_fps;
        else oss << "—";
        oss << " / " << stats.requested_fps << " FPS | " << i18n_.tr("ov_skipped") << stats.frames_skipped;
        draw_text(fg.small, oss.str(), x, y, kTextMuted);
    }
}

void AppUI::handle_side_menu_action(int btn) {
    if (btn == SDL_CONTROLLER_BUTTON_B) {
        sounds_.play(UiSfx::Back);
        side_menu_open_ = false;
        config_.save(Platform::config_path());
        return;
    }
    if (btn == SDL_CONTROLLER_BUTTON_DPAD_UP) {
        side_menu_focus_ = (side_menu_focus_ + 7) % 8;
        sounds_.play(UiSfx::Move);
        return;
    }
    if (btn == SDL_CONTROLLER_BUTTON_DPAD_DOWN) {
        side_menu_focus_ = (side_menu_focus_ + 1) % 8;
        sounds_.play(UiSfx::Move);
        return;
    }
    const int dir = (btn == SDL_CONTROLLER_BUTTON_DPAD_LEFT) ? -1 : 1;
    if (btn == SDL_CONTROLLER_BUTTON_A || btn == SDL_CONTROLLER_BUTTON_DPAD_LEFT || btn == SDL_CONTROLLER_BUTTON_DPAD_RIGHT) {
        sounds_.play(UiSfx::Confirm);
        switch (side_menu_focus_) {
            case 0:
                if (btn == SDL_CONTROLLER_BUTTON_A) {
                    side_menu_open_ = false;
                    config_.save(Platform::config_path());
                }
                break;
            case 1: config_.overlay_enabled = !config_.overlay_enabled; break;
            case 2: {
                StreamProfile& prof = stream_profile();
                int f = (static_cast<int>(prof.filter) + dir + 3) % 3;
                prof.set_filter_manual(static_cast<VideoFilter>(f));
                config_.sync_legacy_from_active();
                break;
            }
            case 3: config_.low_latency_audio = !config_.low_latency_audio; break;
            case 4: config_.fast_vsync_input = !config_.fast_vsync_input; break;
            case 5: config_.touch_input_enabled = !config_.touch_input_enabled; break;
            case 6:
                if (btn == SDL_CONTROLLER_BUTTON_A) {
                    side_menu_open_ = false;
                    clear_video_frame();
                    if (on_quit_game_) on_quit_game_();
                    sounds_.resume();
                    screen_ = UiScreen::MainMenu;
                    if (on_resume_discovery_) on_resume_discovery_();
                }
                break;
            case 7:
                if (btn == SDL_CONTROLLER_BUTTON_A) {
                    side_menu_open_ = false;
                    handle_action_back();
                }
                break;
            default: break;
        }
    }
}

void AppUI::render_side_menu() {
    const auto& fg = active_fonts();
    deko_.draw_rect(0.0f, 0.0f, 1280.0f, 720.0f, 0, 0, 0, 135);
    SDL_Rect panel{840, 0, 440, 720};
    draw_rect(panel, SDL_Color{16, 24, 40, 248}, kBorderFocus, 2);
    draw_text(fg.body, i18n_.tr("side_title"), 1060, 44, kTextPrimary, true, true);

    const StreamProfile& prof = stream_profile();
    const std::pair<std::string, std::string> items[8] = {
        {i18n_.tr("side_resume"), ""},
        {i18n_.tr("row_overlay"), config_.overlay_enabled ? i18n_.tr("val_on") : i18n_.tr("val_off")},
        {i18n_.tr("row_filter"), filter_display_name(prof.filter)},
        {i18n_.tr("row_low_lat_aud"), config_.low_latency_audio ? i18n_.tr("val_minimal") : i18n_.tr("val_standard")},
        {i18n_.tr("row_fast_input"), config_.fast_vsync_input ? i18n_.tr("val_fast_125") : i18n_.tr("val_standard")},
        {i18n_.tr("row_touch_input"), config_.touch_input_enabled ? i18n_.tr("val_on") : i18n_.tr("val_off")},
        {i18n_.tr("side_end_game"), ""},
        {i18n_.tr("side_disconnect"), ""}
    };
    for (int i = 0; i < 8; ++i) {
        const bool foc = (side_menu_focus_ == i);
        SDL_Rect r{864, 92 + i * 68, 392, 58};
        const SDL_Color fill = ((i >= 6) && foc) ? SDL_Color{165, 45, 58, 255}
                             : (foc ? kAccentColor : kPanelColor);
        draw_rounded_card(r, fill, foc ? kBorderFocus : kBorderNormal, 8, foc ? 3 : 1);
        if (items[i].second.empty()) {
            draw_text(fg.body, items[i].first, r.x + r.w / 2, r.y + r.h / 2, kTextPrimary, true, true);
        } else {
            draw_text(fg.small, items[i].first, r.x + 16, r.y + 18, kTextMuted, false, true);
            draw_text(fg.body, items[i].second, r.x + 16, r.y + 42, foc ? kTextPrimary : kGoodGreen, false, true);
        }
    }
    draw_button_hint("a", i18n_.tr("act_select"), 900, 672, false);
    draw_button_hint("b", i18n_.tr("act_back"), 1090, 672, false);
}

void AppUI::draw_vgradient(float x, float y, float w, float h, uint8_t r, uint8_t g, uint8_t b, uint8_t a_top, uint8_t a_bot, int steps) {
    const float sh = h / static_cast<float>(steps);
    for (int i = 0; i < steps; ++i) {
        const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(steps);
        const uint8_t a = static_cast<uint8_t>(a_top + (a_bot - a_top) * t);
        if (a > 0) deko_.draw_rect(x, y + i * sh, w, sh + 0.5f, r, g, b, a);
    }
}

void AppUI::draw_rect(const SDL_Rect& r, SDL_Color fill, SDL_Color border, int border_w) {
    deko_.draw_rect(static_cast<float>(r.x), static_cast<float>(r.y),
                    static_cast<float>(r.w), static_cast<float>(r.h),
                    fill.r, fill.g, fill.b, fill.a);
    if (border_w > 0 && border.a > 0) {
        const float bw = static_cast<float>(border_w);
        const float x = static_cast<float>(r.x), y = static_cast<float>(r.y);
        const float w = static_cast<float>(r.w), h = static_cast<float>(r.h);
        deko_.draw_rect(x, y, w, bw, border.r, border.g, border.b, border.a);
        deko_.draw_rect(x, y + h - bw, w, bw, border.r, border.g, border.b, border.a);
        deko_.draw_rect(x, y + bw, bw, h - 2.0f * bw, border.r, border.g, border.b, border.a);
        deko_.draw_rect(x + w - bw, y + bw, bw, h - 2.0f * bw, border.r, border.g, border.b, border.a);
    }
}

void AppUI::draw_rounded_card(const SDL_Rect& r, SDL_Color fill, SDL_Color border, int radius, int border_w) {
    (void)radius;
    // Soft drop shadow + subtle inner highlight for modern card aesthetic
    deko_.draw_rect(static_cast<float>(r.x + 4), static_cast<float>(r.y + 6),
                    static_cast<float>(r.w), static_cast<float>(r.h), 0, 0, 0, 90);
    draw_rect(r, fill, border, border_w);
    deko_.draw_rect(static_cast<float>(r.x + border_w), static_cast<float>(r.y + border_w),
                    static_cast<float>(r.w - 2 * border_w), 2.0f, 255, 255, 255, 22);
}

void AppUI::draw_icon(const std::string& category, const std::string& name, float x, float y, float w, float h, uint8_t alpha) {
    auto it = romfs_icons_.find(category + "/" + name);
    if (it != romfs_icons_.end() && it->second) {
        deko_.draw_texture(it->second, x, y, w, h, alpha);
    }
}

int AppUI::draw_button_hint(const std::string& btn_icon, const std::string& label, int x, int y, bool align_right) {
    const auto& fg = active_fonts();
    int tw = 0, th = 0;
    if (!label.empty() && fg.small) TTF_SizeUTF8(fg.small, label.c_str(), &tw, &th);
    const int total_w = 28 + (label.empty() ? 0 : (8 + tw));
    const int draw_x = align_right ? (x - total_w) : x;
    draw_icon("buttons", btn_icon, static_cast<float>(draw_x), static_cast<float>(y - 14), 28.0f, 28.0f);
    if (!label.empty()) {
        draw_text(fg.small, label, draw_x + 36, y, kTextPrimary, false, true);
    }
    return total_w + (label.empty() ? 6 : 22);
}

void AppUI::draw_footer(const std::vector<std::pair<std::string, std::string>>& left_actions,
                        const std::vector<std::pair<std::string, std::string>>& right_globals,
                        const StreamProfile* profile) {
    deko_.draw_rect(0.0f, 652.0f, 1280.0f, 68.0f, 6, 8, 14, 248);
    deko_.draw_rect(0.0f, 652.0f, 1280.0f, 1.0f, 64, 92, 138, 150);

    int lx = 36;
    for (const auto& item : left_actions) {
        const int width = draw_button_hint(item.first, item.second, lx, 687, false);
        if (item.first == "x" && settings_tab_ == SettingsTab::Game)
            btn_customize_ = {lx - 10, 652, width, 68};
        lx += width;
    }
    int rx = 1244;
    for (int i = static_cast<int>(right_globals.size()) - 1; i >= 0; --i) {
        const auto& [button, label] = right_globals[static_cast<size_t>(i)];
        const int width = draw_button_hint(button, label, rx, 687, true);
        rx -= width;
        if (button == "b") btn_settings_back_ = {rx + 11, 652, width, 68};
    }
    if (!profile) return;

    // Leave room for translated actions, including Reset in per-game settings.
    const auto& fg = active_fonts();
    const auto mode = AppConfig::resolution_to_string(profile->resolution) + " @ " +
                      std::to_string(profile->fps) + " FPS";
    const auto quality = bitrate_display_name(profile->bitrate_kbps) + " · " + filter_display_name(profile->filter);
    const std::string summary = mode + " · " + quality;
    const auto full = preset_display_name(profile->preset) + " · " + summary;
    const SDL_Color color{188, 208, 236, 235};
    auto centered = [&](const std::string& text, int cy) {
        int width = 0;
        TTF_SizeUTF8(fg.small, text.c_str(), &width, nullptr);
        if (width > rx - lx) return false;
        const int x = std::clamp(kLogicalW / 2 - width / 2, lx, rx - width);
        draw_text(fg.small, text, x, cy, color, false, true);
        return true;
    };
    if (!centered(full, 687) && !centered(summary, 687)) {
        centered(mode, 675);
        centered(quality, 699);
    }
}

void AppUI::draw_text(TTF_Font* font, const std::string& text, int x, int y, SDL_Color color, bool center_x, bool center_y) {
    if (!font || text.empty()) return;
    ++g_text_cache_tick;
    for (auto& e : g_text_cache) {
        if (e.owner == &deko_ && e.font == font && e.text == text &&
            e.color.r == color.r && e.color.g == color.g && e.color.b == color.b && e.color.a == color.a) {
            e.last_use = g_text_cache_tick;
            e.last_frame = g_text_frame_id;
            float dx = static_cast<float>(x), dy = static_cast<float>(y);
            if (center_x) dx -= e.w * 0.5f;
            if (center_y) dy -= e.h * 0.5f;
            deko_.draw_texture(e.tex, dx, dy, static_cast<float>(e.w), static_cast<float>(e.h));
            return;
        }
    }

    SDL_Surface* surf = TTF_RenderUTF8_Blended(font, text.c_str(), color);
    if (!surf) return;
    SDL_Surface* rgba = SDL_ConvertSurfaceFormat(surf, SDL_PIXELFORMAT_ABGR8888, 0);
    SDL_FreeSurface(surf);
    if (!rgba) return;

    const int w = rgba->w, h = rgba->h;
    DekoTexture* tex = nullptr;
    if (g_text_cache.size() >= kMaxTextCacheEntries) {
        size_t lru = g_text_cache.size();
        size_t oldest_any = 0;
        for (size_t i = 0; i < g_text_cache.size(); ++i) {
            if (g_text_cache[i].last_use < g_text_cache[oldest_any].last_use) oldest_any = i;
            if (g_text_cache[i].last_frame + 2 <= g_text_frame_id) {
                if (lru == g_text_cache.size() || g_text_cache[i].last_use < g_text_cache[lru].last_use) {
                    lru = i;
                }
            }
        }
        if (lru < g_text_cache.size()) {
            // Fence-proven idle GPU memory: safe in-place reuse with zero nvMap churn
            CachedTextEntry& slot = g_text_cache[lru];
            if (slot.tex && slot.owner == &deko_ &&
                deko_.update_rgba_texture(slot.tex, rgba->pixels, w, h, rgba->pitch)) {
                SDL_FreeSurface(rgba);
                slot.font = font; slot.text = text; slot.color = color;
                slot.w = w; slot.h = h;
                slot.last_use = g_text_cache_tick;
                slot.last_frame = g_text_frame_id;
                tex = slot.tex;
            } else {
                if (slot.tex && slot.owner) slot.owner->destroy_texture(slot.tex);
                g_text_cache.erase(g_text_cache.begin() + static_cast<long>(lru));
            }
        } else {
            // All cached entries were drawn in the current or previous batch: retire behind GPU fence
            CachedTextEntry& slot = g_text_cache[oldest_any];
            if (slot.tex && slot.owner) slot.owner->destroy_texture(slot.tex);
            g_text_cache.erase(g_text_cache.begin() + static_cast<long>(oldest_any));
        }
    }
    if (!tex) {
        tex = deko_.create_rgba_texture(rgba->pixels, w, h, rgba->pitch, false);
        SDL_FreeSurface(rgba);
        if (!tex) return;
        g_text_cache.push_back(CachedTextEntry{&deko_, font, text, color, tex, w, h, g_text_cache_tick, g_text_frame_id});
    }
    float dx = static_cast<float>(x), dy = static_cast<float>(y);
    if (center_x) dx -= w * 0.5f;
    if (center_y) dy -= h * 0.5f;
    deko_.draw_texture(tex, dx, dy, static_cast<float>(w), static_cast<float>(h));
}

// Bug 4 fix: true pixel-measured word wrap using TTF_SizeUTF8
void AppUI::draw_text_wrapped(TTF_Font* font, const std::string& text, int x, int y, int max_w, int line_step, SDL_Color color, bool center_x) {
    if (!font || text.empty() || max_w <= 10) return;
    const auto lines = settings::wrap(text, max_w, [&](const std::string& line) {
        int width = 0;
        TTF_SizeUTF8(font, line.c_str(), &width, nullptr);
        return width;
    });
    for (size_t i = 0; i < lines.size() && i < 3; ++i) {
        const int draw_x = center_x ? (x + max_w / 2) : x;
        draw_text(font, lines[i], draw_x, y + static_cast<int>(i) * line_step, color, center_x, false);
    }
}

} // namespace switchlink
