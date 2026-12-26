#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace switchlink {

enum class CodecPreference {
    Auto,
    H264,
    HEVC
};

enum class ProfilePreset {
    Low = 0,
    Medium = 1,
    High = 2,
    VeryHigh = 3,
    Custom = 4
};

enum class StreamResolution {
    Res720p = 0,   // 1280x720 (Handheld only)
    Res900p = 1,   // 1600x900 (Handheld supersampling)
    Res1080p = 2,  // 1920x1080 (Handheld supersampling / Docked native)
    Res1440p = 3   // 2560x1440 (Docked supersampling)
};

enum class StreamLaunchMode {
    BigPicture = 0,
    Desktop = 1
};

// Kept for backward compatibility during transition
enum class QualityPreset {
    Fast = 1,
    Balanced = 2,
    Beautiful = 3
};

enum class VideoFilter {
    Bilinear = 0,
    Lanczos2 = 1,
    Lanczos2Sharp = 2
};

struct StreamProfile {
    ProfilePreset preset = ProfilePreset::High;
    StreamResolution resolution = StreamResolution::Res720p;
    int fps = 60;
    int bitrate_kbps = 15000; // -1: Auto, 0: Unlimited (100M), 2000..100000
    bool lanczos = true;
    VideoFilter filter = VideoFilter::Lanczos2;
    QualityPreset host_quality = QualityPreset::Balanced;
    bool dynamic_resolution = true;

    int width() const;
    int height() const;

    void apply_preset(ProfilePreset p, bool is_docked);
    void clamp(bool is_docked);

    void set_resolution_manual(StreamResolution r, bool is_docked);
    int max_fps() const { return resolution == StreamResolution::Res1440p ? 60 : 120; }
    void set_fps_manual(int f);
    void cycle_fps(int direction);
    void set_bitrate_manual(int kbps, bool is_docked);
    void set_lanczos_manual(bool enable);
    void set_filter_manual(VideoFilter f);
    void set_host_quality_manual(QualityPreset q);
};

struct RecentGame {
    uint64_t game_id = 0;
    uint64_t host_client_id = 0;
    std::string title;
};

// Literal colors occupy the entire RGB range. Accent is resolved per source image.
enum class IconBackground : uint32_t {
    White = 0xffffff, Original = 0x0a101c, Black = 0, Accent = 0x1000000
};

constexpr std::array<uint8_t, 3> icon_background_rgb(IconBackground bg) {
    const auto rgb = uint32_t(bg);
    return {uint8_t(rgb >> 16), uint8_t(rgb >> 8), uint8_t(rgb)};
}

// HOME entries outlive the recent list. The system ID names the (PC, game) pair.
struct GameShortcut {
    static constexpr uint64_t prefix = 0x0100580000000000ULL;
    static constexpr uint64_t slots = 0x000000ffffffe000ULL;
    static bool valid_id(uint64_t id) { return (id & ~slots) == prefix; }
    uint64_t program_id = 0;
    RecentGame game;
    int icon_size = 0; // native pixels, never the size after resampling
    // Older entries have no recorded choice. Recompose them on the next manual install.
    std::optional<IconBackground> background = std::nullopt;
    std::string icon_file{}; // Nonempty for user-selected artwork. Never auto-replace it.
    bool show_badge = true;
    bool can_upgrade() const { return icon_file.empty() && icon_size < 512; }
};

struct SavedHost {
    std::string hostname;
    std::string ip;
    uint64_t client_id = 0;
    bool paired = false;
    bool connected_once = false;
    std::string wake_mac = {};
    uint16_t port = 0;
};

struct GameProfile {
    uint64_t game_id = 0;
    StreamProfile handheld;
    StreamProfile docked;
};

bool parse_mac_address(const std::string& text, std::array<uint8_t, 6>& address);
std::array<int16_t, 2> apply_stick_deadzone(int16_t x, int16_t y, int percent);

struct AppConfig {
    StreamProfile handheld;
    StreamProfile docked;

    CodecPreference codec = CodecPreference::HEVC;
    StreamLaunchMode launch_mode = StreamLaunchMode::BigPicture;
    bool overlay_enabled = false;
    bool fec_enabled = false;
    bool low_latency_video = false;
    bool low_latency_audio = false;
    bool fast_vsync_input = false;
    bool touch_input_enabled = true;
    bool auto_reconnect = true;
    int left_stick_deadzone = 0;
    int right_stick_deadzone = 0;
    int ui_sound_volume = 80;
    int stream_volume = 100;

    int language_index = 1; // 0: EN, 1: RU, ... 9: KO
    bool first_run = true;
    bool hotkeys_tutorial_shown = false;

    std::string selected_host_ip;
    uint64_t selected_host_id = 0;
    std::string last_host_ip;
    std::vector<SavedHost> saved_hosts;
    std::set<uint64_t> forgotten_host_ids;
    std::vector<RecentGame> recent_games;
    std::vector<GameProfile> game_profiles;
    std::vector<GameShortcut> game_shortcuts;
    const GameShortcut* shortcut_by_id(uint64_t program_id) const;
    const GameShortcut* shortcut_for(uint64_t host, uint64_t game) const;
    bool select_shortcut_host(const GameShortcut& shortcut);
    bool remove_recent(const RecentGame& game);

    // Legacy mirror fields synced with active_profile()
    int bitrate_kbps = 15000;
    QualityPreset quality = QualityPreset::Balanced;
    bool lanczos_filter = true;

    static constexpr int kMinBitrateKbps = 2000;
    static constexpr int kMaxBitrateKbps = 50000;
    static constexpr int kRecommendedMaxBitrateKbps = 35000;
    static constexpr int kLanguageCount = 8;

    AppConfig();

    static bool is_docked_now();
    const StreamProfile& active_profile() const;
    StreamProfile& active_profile();

    void clamp();
    void sync_legacy_from_active();

    int target_width() const;
    int target_height() const;
    int target_fps() const;
    int active_bitrate_kbps() const;
    bool active_lanczos() const;
    VideoFilter active_filter() const;

    void upsert_saved_host(const SavedHost& host);
    bool forget_host(const SavedHost& host);
    void upsert_recent_game(uint64_t game_id, const std::string& title, uint64_t host_client_id = 0);
    std::vector<RecentGame> recent_games_for_selected() const;
    const SavedHost* find_saved_host(const std::string& ip, uint64_t id = 0) const;
    const SavedHost* selected_host() const { return find_saved_host(selected_host_ip, selected_host_id); }
    static bool matches_discovery(uint64_t id, const std::string& ip, const SavedHost& h) {
        return id ? h.client_id == id : (ip.empty() || h.ip == ip);
    }
    bool matches_selection(const SavedHost& h) const {
        return selected_host_id ? h.client_id == selected_host_id : h.ip == selected_host_ip;
    }
    void select_host(const SavedHost& h) {
        selected_host_id = h.client_id;
        selected_host_ip = last_host_ip = h.ip;
    }
    const GameProfile* find_game_profile(uint64_t game_id) const;
    void save_game_profile(const GameProfile& profile);
    void remove_game_profile(uint64_t game_id);
    bool mark_host_connected_once(const std::string& ip, uint64_t client_id = 0);
    static bool is_valid_stream_pin(const std::string& pin);

    bool save(const std::string& path) const;
    bool load(const std::string& path);

    static std::string codec_to_string(CodecPreference c);
    static CodecPreference codec_from_string(const std::string& s);

    static std::string preset_to_string(ProfilePreset p);
    static ProfilePreset preset_from_string(const std::string& s);

    static std::string resolution_to_string(StreamResolution r);
    static StreamResolution resolution_from_string(const std::string& s, bool is_docked);

    static std::string launch_mode_to_string(StreamLaunchMode m);
    static StreamLaunchMode launch_mode_from_string(const std::string& s);

    static std::string quality_to_string(QualityPreset q);
    static QualityPreset quality_from_string(const std::string& s);
};

} // namespace switchlink
