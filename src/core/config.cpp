#include "core/config.hpp"
#include "core/shortcut_options.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>

#ifdef __SWITCH__
#include <switch.h>
#endif

namespace switchlink {

namespace {

constexpr std::array<int, 4> kStreamFpsOptions{30, 60, 90, 120};

constexpr int normalize_stream_fps(int fps) {
    if (fps <= 45) return 30;
    if (fps <= 75) return 60;
    if (fps <= 105) return 90;
    return 120;
}

std::string trim(const std::string& s) {
    const auto start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    const auto end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

std::string sanitize_field(const std::string& s) {
    std::string out = s;
    for (char& c : out) {
        if (c == '|' || c == ';' || c == '\n' || c == '\r') c = ' ';
    }
    return trim(out);
}

// The title is the last field in each recent-games record. Earlier versions
// removed both separators, so a pipe here can unambiguously escape punctuation.
std::string encode_game_title(const std::string& title) {
    std::string out;
    for (char c : title) {
        if (c == '|') out += "||";
        else if (c == ';') out += "|s";
        else out += (c == '\n' || c == '\r') ? ' ' : c;
    }
    return trim(out);
}

std::string decode_game_title(const std::string& text) {
    std::string out;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '|' && i + 1 < text.size() && (text[i + 1] == '|' || text[i + 1] == 's'))
            out += text[++i] == 's' ? ';' : '|';
        else out += text[i];
    }
    return trim(out);
}

void write_game_mode(std::ostream& out, const StreamProfile& profile) {
    out << ' ' << static_cast<int>(profile.preset) << ' ' << static_cast<int>(profile.resolution)
        << ' ' << profile.fps << ' ' << profile.bitrate_kbps << ' '
        << static_cast<int>(profile.filter) << ' ' << static_cast<int>(profile.host_quality);
}

bool read_game_mode(std::istream& in, bool docked, StreamProfile& profile) {
    int preset, resolution, filter, quality;
    if (!(in >> preset >> resolution >> profile.fps >> profile.bitrate_kbps >> filter >> quality)) return false;
    if (preset < 0 || preset > 4 || resolution < 0 || resolution > 3 ||
        filter < 0 || filter > 2 || quality < 1 || quality > 3) return false;
    profile.preset = static_cast<ProfilePreset>(preset);
    profile.resolution = static_cast<StreamResolution>(resolution);
    profile.filter = static_cast<VideoFilter>(filter);
    profile.lanczos = profile.filter != VideoFilter::Bilinear;
    profile.host_quality = static_cast<QualityPreset>(quality);
    profile.clamp(docked);
    return true;
}

} // namespace

bool parse_mac_address(const std::string& text, std::array<uint8_t, 6>& address) {
    const bool separated = text.size() == 17;
    if (!separated && text.size() != 12) return false;
    auto hex = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    std::array<uint8_t, 6> bytes;
    for (size_t i = 0; i < bytes.size(); ++i) {
        const size_t pos = i * (separated ? 3 : 2);
        const int hi = hex(text[pos]);
        const int lo = hex(text[pos + 1]);
        if (hi < 0 || lo < 0 ||
            (separated && i < bytes.size() - 1 && text[pos + 2] != ':' && text[pos + 2] != '-')) return false;
        bytes[i] = static_cast<uint8_t>(hi * 16 + lo);
    }
    if ((bytes[0] & 1) || std::all_of(bytes.begin(), bytes.end(), [](uint8_t v) { return v == 0; })) return false;
    address = bytes;
    return true;
}

std::array<int16_t, 2> apply_stick_deadzone(int16_t x, int16_t y, int percent) {
    if (percent <= 0) return {x, y};
    constexpr double maximum = 32767.0;
    const double radius = std::hypot(x, y);
    const double deadzone = maximum * std::clamp(percent, 0, 30) / 100.0;
    if (radius <= deadzone) return {0, 0};
    const double scale = (std::min(radius, maximum) - deadzone) * maximum / ((maximum - deadzone) * radius);
    return {static_cast<int16_t>(std::lround(x * scale)), static_cast<int16_t>(std::lround(y * scale))};
}

int StreamProfile::width() const {
    switch (resolution) {
        case StreamResolution::Res720p:  return 1280;
        case StreamResolution::Res900p:  return 1600;
        case StreamResolution::Res1080p: return 1920;
        case StreamResolution::Res1440p: return 2560;
    }
    return 1280;
}

int StreamProfile::height() const {
    switch (resolution) {
        case StreamResolution::Res720p:  return 720;
        case StreamResolution::Res900p:  return 900;
        case StreamResolution::Res1080p: return 1080;
        case StreamResolution::Res1440p: return 1440;
    }
    return 720;
}

void StreamProfile::apply_preset(ProfilePreset p, bool is_docked) {
    preset = p;
    if (p == ProfilePreset::Custom) {
        clamp(is_docked);
        return;
    }
    if (!is_docked) {
        switch (p) {
            case ProfilePreset::Low:
                resolution = StreamResolution::Res720p;
                fps = 30;
                bitrate_kbps = 8000;
                lanczos = false; filter = VideoFilter::Bilinear; host_quality = QualityPreset::Fast;
                break;
            case ProfilePreset::Medium:
                resolution = StreamResolution::Res720p;
                fps = 60;
                bitrate_kbps = 15000;
                lanczos = false; filter = VideoFilter::Bilinear; host_quality = QualityPreset::Balanced;
                break;
            case ProfilePreset::High:
                resolution = StreamResolution::Res900p;
                fps = 60;
                bitrate_kbps = 22000;
                lanczos = true; filter = VideoFilter::Lanczos2; host_quality = QualityPreset::Balanced;
                break;
            case ProfilePreset::VeryHigh:
                resolution = StreamResolution::Res1080p;
                fps = 60;
                bitrate_kbps = AppConfig::kRecommendedMaxBitrateKbps;
                lanczos = true; filter = VideoFilter::Lanczos2Sharp; host_quality = QualityPreset::Beautiful;
                break;
            case ProfilePreset::Custom:
                break;
        }
    } else {
        switch (p) {
            case ProfilePreset::Low:
                resolution = StreamResolution::Res1080p;
                fps = 30;
                bitrate_kbps = 12000;
                lanczos = false; filter = VideoFilter::Bilinear; host_quality = QualityPreset::Fast;
                break;
            case ProfilePreset::Medium:
                resolution = StreamResolution::Res1080p;
                fps = 60;
                bitrate_kbps = 20000;
                lanczos = false; filter = VideoFilter::Bilinear; host_quality = QualityPreset::Balanced;
                break;
            case ProfilePreset::High:
                resolution = StreamResolution::Res1080p;
                fps = 60;
                bitrate_kbps = 30000;
                lanczos = true; filter = VideoFilter::Lanczos2; host_quality = QualityPreset::Balanced;
                break;
            case ProfilePreset::VeryHigh:
                resolution = StreamResolution::Res1080p;
                fps = 60;
                bitrate_kbps = AppConfig::kRecommendedMaxBitrateKbps;
                lanczos = true; filter = VideoFilter::Lanczos2Sharp; host_quality = QualityPreset::Beautiful;
                break;
            case ProfilePreset::Custom:
                break;
        }
    }
}

void StreamProfile::clamp(bool is_docked) {
    // Saved profiles include the actual values, including the older docked
    // Very High preset and its network-test variants. Leave Custom untouched.
    if (is_docked && preset == ProfilePreset::VeryHigh) {
        resolution = StreamResolution::Res1080p;
        fps = std::min(fps, 60);
        bitrate_kbps = std::min(bitrate_kbps, AppConfig::kRecommendedMaxBitrateKbps);
    }
    if (bitrate_kbps != -1) {
        bitrate_kbps = std::clamp(bitrate_kbps, AppConfig::kMinBitrateKbps, AppConfig::kMaxBitrateKbps);
    }
    lanczos = (filter != VideoFilter::Bilinear);
    if (!is_docked) {
        if (resolution == StreamResolution::Res1440p) {
            resolution = StreamResolution::Res1080p;
        }
    } else {
        if (resolution == StreamResolution::Res720p || resolution == StreamResolution::Res900p) {
            resolution = StreamResolution::Res1080p;
        }
    }
    fps = std::min(normalize_stream_fps(fps), max_fps());
}

void StreamProfile::set_resolution_manual(StreamResolution r, bool is_docked) {
    resolution = r;
    preset = ProfilePreset::Custom;
    clamp(is_docked);
}

void StreamProfile::set_fps_manual(int f) {
    fps = std::min(normalize_stream_fps(f), max_fps());
    preset = ProfilePreset::Custom;
}

void StreamProfile::cycle_fps(int direction) {
    if (direction == 0) return;
    const auto end = std::upper_bound(kStreamFpsOptions.begin(), kStreamFpsOptions.end(), max_fps());
    const auto it = std::find(kStreamFpsOptions.begin(), end, std::min(normalize_stream_fps(fps), max_fps()));
    const int index = static_cast<int>(it - kStreamFpsOptions.begin());
    const int count = static_cast<int>(end - kStreamFpsOptions.begin());
    set_fps_manual(kStreamFpsOptions[(index + (direction > 0 ? 1 : -1) + count) % count]);
}

void StreamProfile::set_bitrate_manual(int kbps, bool is_docked) {
    bitrate_kbps = kbps;
    preset = ProfilePreset::Custom;
    clamp(is_docked);
}

void StreamProfile::set_lanczos_manual(bool enable) {
    lanczos = enable;
    filter = enable ? VideoFilter::Lanczos2 : VideoFilter::Bilinear;
    preset = ProfilePreset::Custom;
}

void StreamProfile::set_filter_manual(VideoFilter f) {
    filter = f;
    lanczos = (f != VideoFilter::Bilinear);
    preset = ProfilePreset::Custom;
}

void StreamProfile::set_host_quality_manual(QualityPreset q) {
    host_quality = q;
    preset = ProfilePreset::Custom;
}

AppConfig::AppConfig() {
    handheld.apply_preset(ProfilePreset::Medium, false);
    docked.apply_preset(ProfilePreset::High, true);
    sync_legacy_from_active();
}

bool AppConfig::is_docked_now() {
#ifdef __SWITCH__
    return appletGetOperationMode() == AppletOperationMode_Console;
#else
    return false;
#endif
}

const StreamProfile& AppConfig::active_profile() const {
    return is_docked_now() ? docked : handheld;
}

StreamProfile& AppConfig::active_profile() {
    return is_docked_now() ? docked : handheld;
}

void AppConfig::sync_legacy_from_active() {
    const StreamProfile& p = active_profile();
    bitrate_kbps = p.bitrate_kbps;
    lanczos_filter = p.lanczos;
    quality = (p.width() >= 1920) ? QualityPreset::Beautiful : QualityPreset::Balanced;
    if (!selected_host_ip.empty()) {
        last_host_ip = selected_host_ip;
    } else if (!last_host_ip.empty()) {
        selected_host_ip = last_host_ip;
    }
}

void AppConfig::clamp() {
    handheld.clamp(false);
    docked.clamp(true);
    language_index = std::clamp(language_index, 0, kLanguageCount - 1);
    stream_volume = std::clamp(stream_volume, 0, 100);
    ui_sound_volume = std::clamp(ui_sound_volume, 0, 100);
    left_stick_deadzone = std::clamp(left_stick_deadzone, 0, 30);
    right_stick_deadzone = std::clamp(right_stick_deadzone, 0, 30);
    sync_legacy_from_active();
}

int AppConfig::target_width() const {
    return active_profile().width();
}

int AppConfig::target_height() const {
    return active_profile().height();
}

int AppConfig::target_fps() const {
    return active_profile().fps;
}

int AppConfig::active_bitrate_kbps() const {
    return active_profile().bitrate_kbps;
}

bool AppConfig::active_lanczos() const {
    return active_profile().filter != VideoFilter::Bilinear;
}

VideoFilter AppConfig::active_filter() const {
    return active_profile().filter;
}

void AppConfig::upsert_saved_host(const SavedHost& host) {
    if (host.ip.empty()) return;
    for (auto& existing : saved_hosts) {
        if (host.client_id == 0 && existing.ip == host.ip) return;
        if ((existing.client_id == 0 && existing.ip == host.ip) ||
            (host.client_id != 0 && existing.client_id == host.client_id)) {
            if (matches_selection(existing)) select_host(host);
            if (!host.hostname.empty()) existing.hostname = host.hostname;
            existing.ip = host.ip;
            if (host.client_id != 0) existing.client_id = host.client_id;
            existing.paired = existing.paired || host.paired;
            existing.connected_once = existing.connected_once || host.connected_once;
            if (!host.wake_mac.empty()) existing.wake_mac = host.wake_mac;
            if (host.port != 0) existing.port = host.port;
            return;
        }
    }
    saved_hosts.push_back(host);
}

bool AppConfig::forget_host(const SavedHost& host) {
    const auto id = host.client_id;
    const auto ip = host.ip;
    const bool was_selected = matches_selection(host);
    if (!std::erase_if(saved_hosts, [&](const SavedHost& saved) {
        return id ? saved.client_id == id : saved.client_id == 0 && saved.ip == ip;
    })) return false;

    if (id) {
        forgotten_host_ids.insert(id);
        std::erase_if(recent_games, [id](const RecentGame& game) { return game.host_client_id == id; });
    }
    if (was_selected) {
        if (saved_hosts.empty()) {
            selected_host_id = 0;
            selected_host_ip.clear();
            last_host_ip.clear();
        } else {
            select_host(saved_hosts.front());
        }
    }
    return true;
}

void AppConfig::upsert_recent_game(uint64_t game_id, const std::string& title, uint64_t host_client_id) {
    if (game_id == 0 || title.empty()) return;
    for (auto it = recent_games.begin(); it != recent_games.end(); ++it) {
        if (it->game_id == game_id && (it->host_client_id == host_client_id || it->host_client_id == 0)) {
            recent_games.erase(it);
            break;
        }
    }
    recent_games.insert(recent_games.begin(), RecentGame{game_id, host_client_id, title});
    if (recent_games.size() > 12) recent_games.resize(12);
}

const GameShortcut* AppConfig::shortcut_by_id(uint64_t id) const {
    for (const auto& entry : game_shortcuts) if (entry.program_id == id) return &entry;
    return nullptr;
}

const GameShortcut* AppConfig::shortcut_for(uint64_t host, uint64_t game) const {
    for (const auto& entry : game_shortcuts)
        if (entry.game.host_client_id == host && entry.game.game_id == game) return &entry;
    return nullptr;
}

bool AppConfig::select_shortcut_host(const GameShortcut& shortcut) {
    const auto id = shortcut.game.host_client_id;
    if (!id || forgotten_host_ids.count(id)) return false;
    const auto* host = find_saved_host({}, id);
    if (!host) return false;
    select_host(*host);
    return true;
}

bool AppConfig::remove_recent(const RecentGame& game) {
    const auto id = game.game_id, host = game.host_client_id;
    return std::erase_if(recent_games, [=](const RecentGame& item) {
        return item.game_id == id && item.host_client_id == host;
    }) != 0;
}

std::vector<RecentGame> AppConfig::recent_games_for_selected() const {
    const SavedHost* sh = selected_host();
    const uint64_t cid = sh ? sh->client_id : 0;
    std::vector<RecentGame> out;
    for (const auto& g : recent_games) {
        if (cid == 0 || g.host_client_id == 0 || g.host_client_id == cid) {
            out.push_back(g);
            if (out.size() >= 4) break;
        }
    }
    return out;
}


bool AppConfig::mark_host_connected_once(const std::string& ip, uint64_t client_id) {
    for (auto& h : saved_hosts) {
        const bool match = client_id ? (h.client_id == client_id)
                                     : (h.ip == ip && (ip != selected_host_ip || matches_selection(h)));
        if (match) {
            const bool first_time = !h.connected_once;
            h.connected_once = true;
            return first_time;
        }
    }
    return true;
}

bool AppConfig::is_valid_stream_pin(const std::string& pin) {
    if (pin.size() < 4 || pin.size() > 8) return false;
    return std::all_of(pin.begin(), pin.end(), [](unsigned char c) { return c >= '0' && c <= '9'; });
}

const SavedHost* AppConfig::find_saved_host(const std::string& ip, uint64_t id) const {
    for (const auto& h : saved_hosts) {
        if (id ? h.client_id == id : h.ip == ip) return &h;
    }
    return nullptr;
}

const GameProfile* AppConfig::find_game_profile(uint64_t game_id) const {
    const auto found = std::find_if(game_profiles.begin(), game_profiles.end(), [game_id](const GameProfile& profile) {
        return profile.game_id == game_id;
    });
    return found == game_profiles.end() ? nullptr : &*found;
}

void AppConfig::save_game_profile(const GameProfile& profile) {
    GameProfile entry = profile;
    if (entry.game_id == 0) return;
    entry.handheld.clamp(false);
    entry.docked.clamp(true);
    remove_game_profile(entry.game_id);
    game_profiles.push_back(entry);
}

void AppConfig::remove_game_profile(uint64_t game_id) {
    std::erase_if(game_profiles, [game_id](const GameProfile& profile) { return profile.game_id == game_id; });
}

bool AppConfig::save(const std::string& path) const {
    std::filesystem::path p(path);
    if (p.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(p.parent_path(), ec);
    }

    const std::string tmp_path = path + ".tmp";
    std::ofstream out(tmp_path, std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }

    out << "first_run=" << (first_run ? "1" : "0") << "\n"
        << "hotkeys_tutorial_shown=" << (hotkeys_tutorial_shown ? "1" : "0") << "\n"
        << "language_index=" << language_index << "\n"
        << "codec=" << codec_to_string(codec) << "\n"
        << "launch_mode=" << launch_mode_to_string(launch_mode) << "\n"
        << "overlay_enabled=" << (overlay_enabled ? "1" : "0") << "\n"
        << "fec_enabled=" << (fec_enabled ? "1" : "0") << "\n"
        << "low_latency_video=" << (low_latency_video ? "1" : "0") << "\n"
        << "low_latency_audio=" << (low_latency_audio ? "1" : "0") << "\n"
        << "fast_vsync_input=" << (fast_vsync_input ? "1" : "0") << "\n"
        << "touch_input_enabled=" << (touch_input_enabled ? "1" : "0") << "\n"
        << "auto_reconnect=" << (auto_reconnect ? "1" : "0") << "\n"
        << "left_stick_deadzone=" << left_stick_deadzone << "\n"
        << "right_stick_deadzone=" << right_stick_deadzone << "\n"
        << "stream_volume=" << stream_volume << "\n"
        << "ui_sound_volume=" << ui_sound_volume << "\n"
        << "handheld_filter=" << static_cast<int>(handheld.filter) << "\n"
        << "handheld_quality=" << quality_to_string(handheld.host_quality) << "\n"
        << "docked_filter=" << static_cast<int>(docked.filter) << "\n"
        << "docked_quality=" << quality_to_string(docked.host_quality) << "\n"
        << "selected_host_id=" << selected_host_id << "\n"
        << "selected_host_ip=" << (selected_host_ip.empty() ? last_host_ip : selected_host_ip) << "\n"
        << "last_host_ip=" << (last_host_ip.empty() ? selected_host_ip : last_host_ip) << "\n"
        << "handheld_preset=" << preset_to_string(handheld.preset) << "\n"
        << "handheld_res=" << resolution_to_string(handheld.resolution) << "\n"
        << "handheld_fps=" << handheld.fps << "\n"
        << "handheld_bitrate_kbps=" << handheld.bitrate_kbps << "\n"
        << "handheld_lanczos=" << (handheld.lanczos ? "1" : "0") << "\n"
        << "handheld_dynamic_res=" << (handheld.dynamic_resolution ? "1" : "0") << "\n"
        << "docked_preset=" << preset_to_string(docked.preset) << "\n"
        << "docked_res=" << resolution_to_string(docked.resolution) << "\n"
        << "docked_fps=" << docked.fps << "\n"
        << "docked_bitrate_kbps=" << docked.bitrate_kbps << "\n"
        << "docked_lanczos=" << (docked.lanczos ? "1" : "0") << "\n"
        << "docked_dynamic_res=" << (docked.dynamic_resolution ? "1" : "0") << "\n";

    std::ostringstream hosts_oss;
    for (size_t i = 0; i < saved_hosts.size(); ++i) {
        if (i > 0) hosts_oss << ";";
        hosts_oss << sanitize_field(saved_hosts[i].hostname) << "|"
                  << sanitize_field(saved_hosts[i].ip) << "|"
                  << saved_hosts[i].client_id << "|"
                  << (saved_hosts[i].paired ? "1" : "0") << "|" << (saved_hosts[i].connected_once ? "1" : "0")
                  << "|" << sanitize_field(saved_hosts[i].wake_mac);
        if (saved_hosts[i].port != 0) {
            hosts_oss << "|" << saved_hosts[i].port;
        }
    }
    out << "saved_hosts=" << hosts_oss.str() << "\n";

    std::ostringstream games_oss;
    for (size_t i = 0; i < recent_games.size(); ++i) {
        if (i > 0) games_oss << ";";
        games_oss << recent_games[i].game_id << "|" << recent_games[i].host_client_id << "|" << encode_game_title(recent_games[i].title);
    }
    out << "recent_games=" << games_oss.str() << "\n";
    for (const auto& entry : game_shortcuts) {
        out << "game_shortcut=" << entry.program_id << ' ' << entry.game.host_client_id << ' '
            << entry.game.game_id << ' ' << entry.icon_size << ' ' << encode_game_title(entry.game.title) << '\n';
        if (entry.background)
            out << "game_shortcut_color=" << entry.program_id << ' ' << uint32_t(*entry.background) << '\n';
        if (!entry.show_badge)
            out << "game_shortcut_badge=" << entry.program_id << " 0\n";
        if (shortcut::image_path(entry.icon_file))
            out << "game_shortcut_file=" << entry.program_id << ' ' << entry.icon_file << '\n';
    }
    for (const auto id : forgotten_host_ids) out << "forgotten_host_id=" << id << '\n';
    for (const auto& profile : game_profiles) {
        out << "game_profile=" << profile.game_id;
        write_game_mode(out, profile.handheld);
        write_game_mode(out, profile.docked);
        out << ' ' << (profile.handheld.dynamic_resolution ? 1 : 0)
            << ' ' << (profile.docked.dynamic_resolution ? 1 : 0) << '\n';
    }
    out.flush();
    const bool ok = out.good();
    out.close();
    if (!ok) {
        std::error_code ec;
        std::filesystem::remove(tmp_path, ec);
        return false;
    }
    std::error_code ec;
    std::filesystem::rename(tmp_path, path, ec);
    if (ec) {
        ec.clear();
        std::filesystem::remove(path, ec);
        ec.clear();
        std::filesystem::rename(tmp_path, path, ec);
        if (ec) {
            std::filesystem::remove(tmp_path, ec);
            return false;
        }
    }
    return true;
}

bool AppConfig::load(const std::string& path) {
    std::ifstream in(path);
    if (!in.is_open()) {
        return false;
    }

    bool saw_new_profile_keys = false;
    game_profiles.clear();
    game_shortcuts.clear();
    forgotten_host_ids.clear();
    int legacy_bitrate = 15000;
    bool saw_legacy_bitrate = false;

    std::string line;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';') {
            continue;
        }
        const auto pos = line.find('=');
        if (pos == std::string::npos) {
            continue;
        }
        const std::string key = trim(line.substr(0, pos));
        const std::string val = trim(line.substr(pos + 1));

        if (key == "first_run") {
            first_run = (val == "1" || val == "true" || val == "yes");
        } else if (key == "hotkeys_tutorial_shown") {
            hotkeys_tutorial_shown = (val == "1" || val == "true" || val == "yes");
        } else if (key == "language_index") {
            try { language_index = std::stoi(val); } catch (...) {}
        } else if (key == "codec") {
            codec = codec_from_string(val);
        } else if (key == "launch_mode") {
            launch_mode = launch_mode_from_string(val);
        } else if (key == "overlay_enabled") {
            overlay_enabled = (val == "1" || val == "true" || val == "yes");
        } else if (key == "fec_enabled") {
            fec_enabled = (val == "1" || val == "true" || val == "yes");
        } else if (key == "low_latency_video") {
            low_latency_video = (val == "1" || val == "true" || val == "yes");
        } else if (key == "low_latency_audio") {
            low_latency_audio = (val == "1" || val == "true" || val == "yes");
        } else if (key == "fast_vsync_input") {
            fast_vsync_input = (val == "1" || val == "true" || val == "yes");
        } else if (key == "touch_input_enabled") {
            touch_input_enabled = (val == "1" || val == "true" || val == "yes");
        } else if (key == "auto_reconnect") {
            auto_reconnect = (val == "1" || val == "true" || val == "yes");
        } else if (key == "left_stick_deadzone") {
            try { left_stick_deadzone = std::stoi(val); } catch (...) {}
        } else if (key == "right_stick_deadzone") {
            try { right_stick_deadzone = std::stoi(val); } catch (...) {}
        } else if (key == "stream_volume") {
            try { stream_volume = std::stoi(val); } catch (...) {}
        } else if (key == "game_shortcut") {
            GameShortcut entry;
            std::istringstream values(val);
            auto& game = entry.game;
            if (values >> entry.program_id >> game.host_client_id >> game.game_id >> entry.icon_size &&
                GameShortcut::valid_id(entry.program_id) && game.host_client_id && game.game_id &&
                entry.icon_size >= 0 && entry.icon_size <= 512 &&
                !shortcut_by_id(entry.program_id) && !shortcut_for(game.host_client_id, game.game_id)) {
                std::getline(values >> std::ws, game.title);
                game.title = decode_game_title(game.title);
                if (!game.title.empty()) game_shortcuts.push_back(entry);
            }
        } else if (key == "game_shortcut_bg" || key == "game_shortcut_color" ||
                   key == "game_shortcut_file" || key == "game_shortcut_badge") {
            uint64_t id;
            std::istringstream values(val);
            if (!(values >> id)) continue;
            for (auto& item : game_shortcuts) {
                if (item.program_id != id) continue;
                if (key == "game_shortcut_badge") {
                    int enabled;
                    if (values >> enabled && (enabled == 0 || enabled == 1)) item.show_badge = enabled != 0;
                } else if (key == "game_shortcut_file") {
                    std::string path;
                    std::getline(values >> std::ws, path);
                    if (shortcut::image_path(path)) item.icon_file = std::move(path);
                } else {
                    int color;
                    if (!(values >> color) || color < 0) break;
                    if (key == "game_shortcut_bg") {
                        constexpr IconBackground old[] = {IconBackground::White, IconBackground::Original, IconBackground::Black};
                        if (color <= 2) item.background = old[color];
                    } else if (color <= int(IconBackground::Accent)) item.background = IconBackground(color);
                }
                break;
            }
        } else if (key == "game_profile") {
            GameProfile profile;
            std::istringstream entry(val);
            if ((entry >> profile.game_id) && read_game_mode(entry, false, profile.handheld) &&
                read_game_mode(entry, true, profile.docked)) {
                int hh_dyn = 1, dk_dyn = 1;
                if (entry >> hh_dyn >> dk_dyn) {
                    profile.handheld.dynamic_resolution = (hh_dyn != 0);
                    profile.docked.dynamic_resolution = (dk_dyn != 0);
                }
                save_game_profile(profile);
            }
        } else if (key == "ui_sound_volume") {
            try { ui_sound_volume = std::stoi(val); } catch (...) {}
        } else if (key == "handheld_filter") {
            try { handheld.filter = static_cast<VideoFilter>(std::clamp(std::stoi(val), 0, 2)); } catch (...) {}
        } else if (key == "handheld_quality") {
            handheld.host_quality = quality_from_string(val);
        } else if (key == "docked_filter") {
            try { docked.filter = static_cast<VideoFilter>(std::clamp(std::stoi(val), 0, 2)); } catch (...) {}
        } else if (key == "docked_quality") {
            docked.host_quality = quality_from_string(val);
        } else if (key == "forgotten_host_id") {
            try {
                const auto id = std::stoull(val);
                if (id) forgotten_host_ids.insert(id);
            } catch (...) {}
        } else if (key == "selected_host_id") {
            try { selected_host_id = std::stoull(val); } catch (...) { selected_host_id = 0; }
        } else if (key == "selected_host_ip") {
            selected_host_ip = val;
        } else if (key == "last_host_ip") {
            last_host_ip = val;
        } else if (key == "handheld_preset") {
            saw_new_profile_keys = true;
            handheld.preset = preset_from_string(val);
        } else if (key == "handheld_res") {
            saw_new_profile_keys = true;
            handheld.resolution = resolution_from_string(val, false);
        } else if (key == "handheld_fps") {
            try { handheld.fps = std::stoi(val); } catch (...) {}
        } else if (key == "handheld_bitrate_kbps") {
            try { handheld.bitrate_kbps = std::stoi(val); } catch (...) {}
        } else if (key == "handheld_lanczos") {
            handheld.lanczos = (val == "1" || val == "true" || val == "yes");
        } else if (key == "handheld_dynamic_res") {
            handheld.dynamic_resolution = (val == "1" || val == "true" || val == "yes");
        } else if (key == "docked_preset") {
            saw_new_profile_keys = true;
            docked.preset = preset_from_string(val);
        } else if (key == "docked_res") {
            saw_new_profile_keys = true;
            docked.resolution = resolution_from_string(val, true);
        } else if (key == "docked_fps") {
            try { docked.fps = std::stoi(val); } catch (...) {}
        } else if (key == "docked_bitrate_kbps") {
            try { docked.bitrate_kbps = std::stoi(val); } catch (...) {}
        } else if (key == "docked_lanczos") {
            docked.lanczos = (val == "1" || val == "true" || val == "yes");
        } else if (key == "docked_dynamic_res") {
            docked.dynamic_resolution = (val == "1" || val == "true" || val == "yes");
        } else if (key == "saved_hosts") {
            saved_hosts.clear();
            std::stringstream ss(val);
            std::string item;
            while (std::getline(ss, item, ';')) {
                item = trim(item);
                if (item.empty()) continue;
                std::stringstream iss(item);
                std::string h_name, h_ip, h_id, h_paired, h_conn, h_mac, h_port;
                std::getline(iss, h_name, '|');
                std::getline(iss, h_ip, '|');
                std::getline(iss, h_id, '|');
                std::getline(iss, h_paired, '|');
                std::getline(iss, h_conn, '|');
                std::getline(iss, h_mac, '|');
                std::getline(iss, h_port, '|');
                SavedHost sh;
                sh.hostname = trim(h_name);
                sh.ip = trim(h_ip);
                try { sh.client_id = std::stoull(trim(h_id)); } catch (...) { sh.client_id = 0; }
                sh.paired = (trim(h_paired) == "1");
                sh.connected_once = (trim(h_conn) == "1");
                std::array<uint8_t, 6> mac;
                if (parse_mac_address(h_mac, mac)) sh.wake_mac = h_mac;
                if (!h_port.empty()) {
                    try {
                        const int port_num = std::stoi(trim(h_port));
                        if (port_num > 0 && port_num <= 65535) {
                            sh.port = static_cast<uint16_t>(port_num);
                        }
                    } catch (...) {}
                }
                if (!sh.ip.empty()) {
                    saved_hosts.push_back(sh);
                }
            }
        } else if (key == "recent_games") {
            recent_games.clear();
            std::stringstream ss(val);
            std::string item;
            while (std::getline(ss, item, ';')) {
                item = trim(item);
                if (item.empty()) continue;
                const auto bar = item.find('|');
                if (bar == std::string::npos) continue;
                RecentGame rg;
                try { rg.game_id = std::stoull(trim(item.substr(0, bar))); } catch (...) { rg.game_id = 0; }
                const std::string rest = item.substr(bar + 1);
                const auto bar2 = rest.find('|');
                if (bar2 != std::string::npos) {
                    try { rg.host_client_id = std::stoull(trim(rest.substr(0, bar2))); } catch (...) {}
                    rg.title = decode_game_title(rest.substr(bar2 + 1));
                } else {
                    rg.title = trim(rest);
                }
                if (rg.game_id != 0 && !rg.title.empty()) {
                    recent_games.push_back(rg);
                }
            }
        } else if (key == "bitrate_kbps") {
            try { legacy_bitrate = std::stoi(val); saw_legacy_bitrate = true; } catch (...) {}
        } else if (key == "lanczos_filter") {
            lanczos_filter = (val == "1" || val == "true" || val == "yes");
        }
    }

    if (!saw_new_profile_keys && saw_legacy_bitrate) {
        handheld.bitrate_kbps = legacy_bitrate;
        handheld.lanczos = lanczos_filter;
    }
    if (selected_host_ip.empty() && !last_host_ip.empty()) {
        selected_host_ip = last_host_ip;
    }
    if (!selected_host_ip.empty() && saved_hosts.empty()) {
        SavedHost sh;
        sh.hostname = selected_host_ip;
        sh.ip = selected_host_ip;
        sh.paired = true;
        saved_hosts.push_back(sh);
    }

    clamp();
    if (const auto* selected = selected_host()) select_host(*selected);
    else selected_host_id = 0;
    return true;
}

std::string AppConfig::codec_to_string(CodecPreference c) {
    switch (c) {
        case CodecPreference::H264: return "H264";
        case CodecPreference::HEVC: return "HEVC";
        case CodecPreference::Auto: return "AUTO";
    }
    return "HEVC";
}

CodecPreference AppConfig::codec_from_string(const std::string& s) {
    if (s == "H264" || s == "h264") return CodecPreference::H264;
    if (s == "AUTO" || s == "auto") return CodecPreference::Auto;
    return CodecPreference::HEVC;
}

std::string AppConfig::preset_to_string(ProfilePreset p) {
    switch (p) {
        case ProfilePreset::Low:      return "LOW";
        case ProfilePreset::Medium:   return "MEDIUM";
        case ProfilePreset::High:     return "HIGH";
        case ProfilePreset::VeryHigh: return "VERY_HIGH";
        case ProfilePreset::Custom:   return "CUSTOM";
    }
    return "HIGH";
}

ProfilePreset AppConfig::preset_from_string(const std::string& s) {
    if (s == "LOW" || s == "low") return ProfilePreset::Low;
    if (s == "MEDIUM" || s == "medium") return ProfilePreset::Medium;
    if (s == "HIGH" || s == "high") return ProfilePreset::High;
    if (s == "VERY_HIGH" || s == "very_high") return ProfilePreset::VeryHigh;
    return ProfilePreset::Custom;
}

std::string AppConfig::resolution_to_string(StreamResolution r) {
    switch (r) {
        case StreamResolution::Res720p:  return "720p";
        case StreamResolution::Res900p:  return "900p";
        case StreamResolution::Res1080p: return "1080p";
        case StreamResolution::Res1440p: return "1440p";
    }
    return "1080p";
}

StreamResolution AppConfig::resolution_from_string(const std::string& s, bool is_docked) {
    if (s == "720p" || s == "1280x720") return is_docked ? StreamResolution::Res1080p : StreamResolution::Res720p;
    if (s == "900p" || s == "1600x900") return is_docked ? StreamResolution::Res1080p : StreamResolution::Res900p;
    if (s == "1440p" || s == "2560x1440") return is_docked ? StreamResolution::Res1440p : StreamResolution::Res1080p;
    return StreamResolution::Res1080p;
}

std::string AppConfig::launch_mode_to_string(StreamLaunchMode m) {
    return (m == StreamLaunchMode::Desktop) ? "DESKTOP" : "BIG_PICTURE";
}

StreamLaunchMode AppConfig::launch_mode_from_string(const std::string& s) {
    if (s == "DESKTOP" || s == "desktop") return StreamLaunchMode::Desktop;
    return StreamLaunchMode::BigPicture;
}

std::string AppConfig::quality_to_string(QualityPreset q) {
    switch (q) {
        case QualityPreset::Fast:      return "FAST";
        case QualityPreset::Balanced:  return "BALANCED";
        case QualityPreset::Beautiful: return "BEAUTIFUL";
    }
    return "BALANCED";
}

QualityPreset AppConfig::quality_from_string(const std::string& s) {
    if (s == "FAST" || s == "fast") return QualityPreset::Fast;
    if (s == "BEAUTIFUL" || s == "beautiful") return QualityPreset::Beautiful;
    return QualityPreset::Balanced;
}

} // namespace switchlink
