#pragma once

#include "core/config.hpp"
#include "core/game_shortcuts.hpp"
#include "ui/settings_layout.hpp"
#include "ui/shortcut_editor.hpp"
#include "core/cover_loader.hpp"
#include "core/i18n.hpp"
#include "core/logger.hpp"
#include "core/release_updater.hpp"
#include "core/telemetry.hpp"
#include "core/ui_sounds.hpp"
#include "ui/deko_renderer.hpp"
#include "video/video_decoder.hpp"

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <switch.h>

#include <atomic>
#include <array>
#include <cstdint>
#include <pthread.h>
#include <functional>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace switchlink {

enum class UiScreen {
    FirstRunLanguage,
    FirstRunNetOffer,
    MainMenu,
    HostPicker,
    Settings,
    NetworkTest,
    Streaming
};

class AppUI {
public:
    AppUI(AppConfig& config, Logger& logger, TelemetryStore& telemetry, I18n& i18n);
    ~AppUI();

    bool init();
    bool launch_home_game();
    void shutdown();

    void set_connect_callback(std::function<void(uint64_t, bool)> cb) { on_connect_ = std::move(cb); }
    void set_scan_hosts_callback(std::function<void()> cb) { on_scan_hosts_ = std::move(cb); }
    void set_resume_discovery_callback(std::function<void()> cb) { on_resume_discovery_ = std::move(cb); }
    void set_stream_pin_requester(std::function<bool(bool&, std::string&)> cb) { on_take_pin_prompt_ = std::move(cb); }
    void set_stream_pin_submitter(std::function<void(const std::string&)> cb) { on_submit_stream_pin_ = std::move(cb); }
    using BridgeCallback = std::function<bool(const SavedHost&, std::string_view)>;
    void set_bridge_callbacks(BridgeCallback configure, std::function<const char*()> notice) {
        on_bridge_ = std::move(configure);
        bridge_notice_ = std::move(notice);
    }
    void set_forget_host_callback(std::function<bool(const SavedHost&)> cb) { on_forget_host_ = std::move(cb); }
    void set_net_test_callback(std::function<void()> cb) { on_net_test_ = std::move(cb); }
    void set_disconnect_callback(std::function<void()> cb) { on_disconnect_ = std::move(cb); }
    void set_quit_game_callback(std::function<void()> cb) { on_quit_game_ = std::move(cb); }
    void set_sdl_event_callback(std::function<void(const SDL_Event&)> cb) { on_sdl_event_ = std::move(cb); }
    void set_frame_upload(std::function<void(uint16_t, bool)> cb) { on_frame_upload_ = std::move(cb); }
    void set_frame_result(std::function<void(uint16_t, bool)> cb) { on_frame_result_ = std::move(cb); }
    void set_frame_consumer(std::function<bool(DecodedFrameNV12&)> cb) { on_consume_frame_ = std::move(cb); }
    void set_frame_waiter(std::function<bool(int)> cb) { on_wait_frame_ = std::move(cb); }
    void set_guide_pulse_callback(std::function<void()> cb) { on_guide_pulse_ = std::move(cb); }
    void set_focus_lost_callback(std::function<void()> cb) { on_focus_lost_ = std::move(cb); }
    void set_focus_gained_callback(std::function<void()> cb) { on_focus_gained_ = std::move(cb); }
    void set_fast_input_callback(std::function<void()> cb) { on_fast_input_ = std::move(cb); }
    void set_touch_callback(std::function<void(int, uint64_t, float, float)> cb) { on_touch_ = std::move(cb); }
    void set_manual_ip_callback(std::function<void(const std::string&)> cb) { on_manual_ip_ = std::move(cb); }
    void set_host_disconnected_checker(std::function<bool()> cb) { on_check_host_disc_ = std::move(cb); }
    void set_reconnect_checker(std::function<bool()> cb) { on_reconnect_started_ = std::move(cb); }
    void set_wake_callback(std::function<bool(const SavedHost&)> cb) { on_wake_ = std::move(cb); }
    void set_desktop_failed_checker(std::function<bool()> cb) { on_check_desktop_fail_ = std::move(cb); }

    void upload_video_frame(DecodedFrameNV12& frame);
    void clear_video_frame(bool report_pending = true);
    void set_screen(UiScreen screen) { screen_ = screen; }
    UiScreen screen() const { return screen_; }
    SDL_GameController* controller() const { return controller_; }
    SDL_JoystickID controller_instance_id() const;

    bool poll_and_render();

private:
    struct FontGroup {
        TTF_Font* title = nullptr;
        TTF_Font* body = nullptr;
        TTF_Font* small = nullptr;
    };

    struct Particle {
        float x = 0.0f, y = 0.0f;
        float vx = 0.0f, vy = 0.0f;
        float size = 4.0f;
        uint8_t r = 80, g = 180, b = 255, a = 60;
    };

    bool load_fonts();
    void load_romfs_assets();
    void free_romfs_assets();
    void init_particles();
    void update_and_draw_background(float dt);
    void start_fade_out_then(std::function<void()> action);
    void trigger_home_shortcut_install();
    void begin_connect_to_host(const std::string& ip, uint64_t game_id, bool check_first_time_offer);
    void launch_stream_with_tutorial_check(uint64_t game_id, bool bridge_lan_test = false);

    const FontGroup& active_fonts() const;
    const FontGroup& fonts_for_lang(int lang_idx) const;

    int current_tab_row_count() const;
    int main_host_tile_count() const;
    int main_tile_count() const;
    SDL_Rect main_tile_rect(int index, bool focused) const;
    void center_main_tile();
    void switch_settings_tab(int delta);
    void open_settings(SettingsTab tab, int focus = 0);
    const GameShortcut* settings_shortcut() const;
    void select_settings_tile();
    void render_settings_tiles();
    SDL_Rect settings_tile_rect(int index) const;
    SDL_Rect settings_row_rect(int index) const;
    std::string settings_heading() const;
    void show_toast(const char* key, uint64_t duration = 3200, bool bottom = false);
    std::array<SDL_Rect, 2> main_tabs() const;
    void apply_net_test_recommendations();
    void handle_main_secondary();
    bool edit_wake_mac(SavedHost& host);
    void wake_selected_host(SavedHost& host);
    void prompt_forget_host();
    void confirm_forget_host();
    StreamProfile& settings_profile(bool docked);
    StreamProfile& stream_profile();
    std::string main_secondary_label() const;
    DekoTexture* get_or_load_cover(uint64_t game_id);
    void clear_cover_cache();

    void handle_action_up();
    void handle_action_down();
    void handle_action_left();
    void handle_action_right();
    void handle_action_confirm();
    void handle_action_back();
    void handle_click_at(int x, int y);

    void cycle_selected_host(int dir);
    void adjust_setting(int row, int dir);
    std::string current_host_display() const;
    std::string preset_display_name(ProfilePreset p) const;
    std::string quality_display_name(QualityPreset q) const;
    std::string filter_display_name(VideoFilter f) const;
    std::string bitrate_display_name(int kbps) const;
    void open_manual_ip_keyboard();
    settings::BridgeSelection bridge_selection(int step = 0) const;
    void cycle_bridge_host(int step);
    void select_bridge_action();
    void configure_bridge(const SavedHost& host);
    void render_bridge();
    void render_about();
    enum class Prompt { None, Bridge, Update };
    void respond_to_prompt(bool accept);
    void render_prompt();
    std::string route_label(const StreamStats& stats) const;
    void prompt_host_stream_pin(bool rejected, const std::string& host_name);
    bool poll_stream_sdl_events();
    void handle_side_menu_action(int btn);
    void render_side_menu();
    void render_hotkeys_tutorial_popup();
    void render_applet_warning_popup();
    void render_desktop_fail_popup();
    void render_forget_host_popup();

    void render_first_run();
    void render_language_picker(bool first_run);
    bool language_picker_open() const;
    void confirm_language();
    int language_before_picker_ = 0;
    void render_first_run_net_offer();
    void render_main_menu();
    void scan_hosts();
    void render_host_picker();
    void render_settings();
    void render_network_test();
    bool render_streaming();
    void render_overlay(const StreamStats& stats);

    void draw_rect(const SDL_Rect& r, SDL_Color fill, SDL_Color border, int border_w = 2);
    void draw_vgradient(float x, float y, float w, float h, uint8_t r, uint8_t g, uint8_t b, uint8_t a_top, uint8_t a_bot, int steps = 16);
    void draw_rounded_card(const SDL_Rect& r, SDL_Color fill, SDL_Color border, int radius = 10, int border_w = 2);
    void draw_icon(const std::string& category, const std::string& name, float x, float y, float w, float h, uint8_t alpha = 255);
    int draw_button_hint(const std::string& btn_icon, const std::string& label, int x, int y, bool align_right = false);
    void draw_footer(const std::vector<std::pair<std::string, std::string>>& left_actions,
                     const std::vector<std::pair<std::string, std::string>>& right_globals,
                     const StreamProfile* profile = nullptr);
    void draw_text(TTF_Font* font, const std::string& text, int x, int y, SDL_Color color, bool center_x = false, bool center_y = false);
    void draw_text_wrapped(TTF_Font* font, const std::string& text, int x, int y, int max_w, int line_step, SDL_Color color, bool center_x = false);

    AppConfig& config_;
    Logger& logger_;
    TelemetryStore& telemetry_;
    I18n& i18n_;
    ReleaseUpdater updater_;
    GameShortcuts shortcuts_;

    DekoRenderer deko_;
    UiSounds sounds_;
    SDL_GameController* controller_ = nullptr;
    DecodedFrameNV12 current_video_frame_;
    DecodedFrameNV12 side_video_frame_;
    bool has_video_frame_ = false;
    bool current_frame_pending_ = false;
    bool side_frame_pending_ = false;
    bool current_frame_submitted_ = false;
    bool side_frame_submitted_ = false;
    bool has_side_frame_ = false;
    bool touch_was_down_ = false;
    bool was_in_focus_ = true;
    bool was_docked_ = false;
    bool is_applet_mode_ = false;
    bool side_menu_open_ = false;
    int side_menu_focus_ = 0;
    HidTouchScreenState prev_stream_touch_{};

    FontGroup font_groups_[3]{};
    DekoTexture* bg_tex_ = nullptr;
    std::unordered_map<std::string, DekoTexture*> romfs_icons_;
    std::vector<Particle> particles_;
    uint64_t last_frame_ms_ = 0;
    int stick_dir_x_ = 0;
    int stick_dir_y_ = 0;
    uint64_t stick_next_ms_ = 0;

    float fade_alpha_ = 1.0f;
    int fade_dir_ = -1; // -1: fading in from black, +1: fading out to black, 0: idle
    std::function<void()> pending_fade_action_;

    UiScreen screen_ = UiScreen::MainMenu;
    UiScreen net_test_return_screen_ = UiScreen::Settings;
    SettingsTab settings_tab_ = SettingsTab::Root;
    float settings_entrance_ = 0, main_tab_pos_ = 0;
    std::array<float, 6> settings_lift_{};
    RecentGame settings_game_;
    friend class ShortcutEditor;
    ShortcutEditor editor_{*this};
    SDL_Rect btn_customize_{};
    GameProfile game_profile_draft_;
    bool game_profile_dirty_ = false;

    int main_tab_ = 0; // 0: Games, 1: Users (PCs)
    int tile_focus_ = 0;
    float tile_scroll_ = 0.0f;
    float tile_scroll_target_ = 0.0f;
    int settings_focus_ = 0;
    int net_offer_focus_ = 0;
    int picker_focus_ = 0;
    int net_result_focus_ = 0;
    bool net_rec_applied_ = false;
    bool show_hotkeys_popup_ = false;
    bool show_applet_popup_ = false;
    bool show_desktop_fail_popup_ = false;
    SavedHost host_to_forget_;
    bool unlink_bridge_only_ = false;
    Prompt prompt_ = Prompt::None;
    uint64_t bridge_host_id_ = 0;
    uint64_t pairing_host_id_ = 0;
    uint64_t pending_stream_game_id_ = 0;
    bool pending_bridge_lan_test_ = false;
    std::string log_clear_status_;
    std::string toast_text_;
    bool toast_bottom_ = false;
    uint64_t toast_until_ms_ = 0;

    std::unordered_map<uint64_t, DekoTexture*> cover_textures_;
    std::unordered_set<uint64_t, std::hash<uint64_t>> cover_failed_;
    std::mutex cover_mutex_;
    std::atomic<bool> cover_cancelled_{false};
    pthread_t cover_thread_{};
    bool cover_thread_joinable_ = false;
    std::unordered_set<uint64_t> cover_fetching_;
    std::unordered_map<uint64_t, DecodedCoverRGBA> cover_decoded_ready_;

    SDL_Rect btn_first_run_ok_{460, 560, 360, 64};
    SDL_Rect btn_offer_run_{260, 440, 350, 68};
    SDL_Rect btn_offer_skip_{670, 440, 350, 68};
    SDL_Rect btn_forget_host_{};
    SDL_Rect btn_main_secondary_{}, btn_main_scan_{}, btn_main_home_{}, btn_main_settings_{};
    SDL_Rect btn_settings_back_{};

    std::function<void(uint64_t, bool)> on_connect_;
    std::function<void()> on_scan_hosts_;
    std::function<void()> on_resume_discovery_;
    std::function<bool(bool&, std::string&)> on_take_pin_prompt_;
    std::function<void(const std::string&)> on_submit_stream_pin_;
    BridgeCallback on_bridge_;
    std::function<const char*()> bridge_notice_;
    std::function<bool(const SavedHost&)> on_forget_host_;
    std::function<void()> on_net_test_;
    std::function<void()> on_disconnect_;
    std::function<void()> on_quit_game_;
    std::function<void(const SDL_Event&)> on_sdl_event_;
    std::function<void(uint16_t, bool)> on_frame_upload_;
    std::function<void(uint16_t, bool)> on_frame_result_;
    std::function<bool(DecodedFrameNV12&)> on_consume_frame_;
    std::function<bool(int)> on_wait_frame_;
    double late_latch_wait_ms_ = 0.0;
    uint64_t render_start_tick_ = 0;
    double render_cpu_ms_ = 0.0;
    uint64_t last_decoded_tick_ = 0;
    double decoded_interval_ms_ = 0.0;
    std::array<double, 96> queue_samples_{};
    std::array<double, 96> submit_samples_{};
    size_t latency_samples_ = 0;
    double queue_p95_ms_ = -1.0;
    double submit_p95_ms_ = -1.0;
    uint64_t last_latency_log_ms_ = 0;
    uint64_t presentation_window_ms_ = 0;
    uint32_t presentation_count_ = 0;
    double presentation_fps_ = 0.0;
    std::function<void()> on_guide_pulse_;
    std::function<void()> on_focus_lost_;
    std::function<void()> on_focus_gained_;
    std::function<void()> on_fast_input_;
    std::function<void(int, uint64_t, float, float)> on_touch_;
    std::function<void(const std::string&)> on_manual_ip_;
    std::function<bool()> on_check_host_disc_;
    std::function<bool()> on_reconnect_started_;
    std::function<bool(const SavedHost&)> on_wake_;
    std::function<bool()> on_check_desktop_fail_;
};

} // namespace switchlink
