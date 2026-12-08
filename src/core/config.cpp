#include "core/config.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

#ifdef __SWITCH__
#include <switch.h>
#endif

namespace switchlink {

namespace {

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

} // namespace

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
                bitrate_kbps = 35000;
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
                resolution = StreamResolution::Res1440p;
                fps = 60;
                bitrate_kbps = 50000;
                lanczos = true; filter = VideoFilter::Lanczos2Sharp; host_quality = QualityPreset::Beautiful;
                break;
            case ProfilePreset::Custom:
                break;
        }
    }
}

void StreamProfile::clamp(bool is_docked) {
    if (bitrate_kbps != -1) {
        bitrate_kbps = std::clamp(bitrate_kbps, AppConfig::kMinBitrateKbps, AppConfig::kMaxBitrateKbps);
    }
    lanczos = (filter != VideoFilter::Bilinear);
    fps = (fps <= 45) ? 30 : 60;
    if (!is_docked) {
        if (resolution == StreamResolution::Res1440p) {
            resolution = StreamResolution::Res1080p;
        }
    } else {
        if (resolution == StreamResolution::Res720p || resolution == StreamResolution::Res900p) {
            resolution = StreamResolution::Res1080p;
        }
    }
}

void StreamProfile::set_resolution_manual(StreamResolution r, bool is_docked) {
    resolution = r;
    preset = ProfilePreset::Custom;
    clamp(is_docked);
}

void StreamProfile::set_fps_manual(int f) {
    fps = (f <= 45) ? 30 : 60;
    preset = ProfilePreset::Custom;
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
    ui_sound_volume = std::clamp(ui_sound_volume, 0, 100);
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
        if (existing.ip == host.ip || (host.client_id != 0 && existing.client_id == host.client_id)) {
            if (!host.hostname.empty()) existing.hostname = host.hostname;
            existing.ip = host.ip;
            if (host.client_id != 0) existing.client_id = host.client_id;
            existing.paired = existing.paired || host.paired;
            existing.connected_once = existing.connected_once || host.connected_once;
            return;
        }
    }
    saved_hosts.push_back(host);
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

std::vector<RecentGame> AppConfig::recent_games_for_selected() const {
    const SavedHost* sh = find_saved_host(selected_host_ip);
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


bool AppConfig::mark_host_connected_once(const std::string& ip) {
    for (auto& h : saved_hosts) {
        if (h.ip == ip) {
            const bool first_time = !h.connected_once;
            h.connected_once = true;
            return first_time;
        }
    }
    return true;
}

const SavedHost* AppConfig::find_saved_host(const std::string& ip) const {
    for (const auto& h : saved_hosts) {
        if (h.ip == ip) return &h;
    }
    return nullptr;
}

bool AppConfig::save(const std::string& path) const {
    std::filesystem::path p(path);
    if (p.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(p.parent_path(), ec);
    }

    std::ofstream out(path, std::ios::trunc);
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
        << "ui_sound_volume=" << ui_sound_volume << "\n"
        << "handheld_filter=" << static_cast<int>(handheld.filter) << "\n"
        << "handheld_quality=" << quality_to_string(handheld.host_quality) << "\n"
        << "docked_filter=" << static_cast<int>(docked.filter) << "\n"
        << "docked_quality=" << quality_to_string(docked.host_quality) << "\n"
        << "selected_host_ip=" << (selected_host_ip.empty() ? last_host_ip : selected_host_ip) << "\n"
        << "last_host_ip=" << (last_host_ip.empty() ? selected_host_ip : last_host_ip) << "\n"
        << "handheld_preset=" << preset_to_string(handheld.preset) << "\n"
        << "handheld_res=" << resolution_to_string(handheld.resolution) << "\n"
        << "handheld_fps=" << handheld.fps << "\n"
        << "handheld_bitrate_kbps=" << handheld.bitrate_kbps << "\n"
        << "handheld_lanczos=" << (handheld.lanczos ? "1" : "0") << "\n"
        << "docked_preset=" << preset_to_string(docked.preset) << "\n"
        << "docked_res=" << resolution_to_string(docked.resolution) << "\n"
        << "docked_fps=" << docked.fps << "\n"
        << "docked_bitrate_kbps=" << docked.bitrate_kbps << "\n"
        << "docked_lanczos=" << (docked.lanczos ? "1" : "0") << "\n";

    std::ostringstream hosts_oss;
    for (size_t i = 0; i < saved_hosts.size(); ++i) {
        if (i > 0) hosts_oss << ";";
        hosts_oss << sanitize_field(saved_hosts[i].hostname) << "|"
                  << sanitize_field(saved_hosts[i].ip) << "|"
                  << saved_hosts[i].client_id << "|"
                  << (saved_hosts[i].paired ? "1" : "0") << "|" << (saved_hosts[i].connected_once ? "1" : "0");
    }
    out << "saved_hosts=" << hosts_oss.str() << "\n";

    std::ostringstream games_oss;
    for (size_t i = 0; i < recent_games.size(); ++i) {
        if (i > 0) games_oss << ";";
        games_oss << recent_games[i].game_id << "|" << recent_games[i].host_client_id << "|" << sanitize_field(recent_games[i].title);
    }
    out << "recent_games=" << games_oss.str() << "\n";
    return out.good();
}

bool AppConfig::load(const std::string& path) {
    std::ifstream in(path);
    if (!in.is_open()) {
        return false;
    }

    bool saw_new_profile_keys = false;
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
        } else if (key == "saved_hosts") {
            saved_hosts.clear();
            std::stringstream ss(val);
            std::string item;
            while (std::getline(ss, item, ';')) {
                item = trim(item);
                if (item.empty()) continue;
                std::stringstream iss(item);
                std::string h_name, h_ip, h_id, h_paired, h_conn;
                std::getline(iss, h_name, '|');
                std::getline(iss, h_ip, '|');
                std::getline(iss, h_id, '|');
                std::getline(iss, h_paired, '|');
                std::getline(iss, h_conn, '|');
                SavedHost sh;
                sh.hostname = trim(h_name);
                sh.ip = trim(h_ip);
                try { sh.client_id = std::stoull(trim(h_id)); } catch (...) { sh.client_id = 0; }
                sh.paired = (trim(h_paired) == "1");
                sh.connected_once = (trim(h_conn) == "1");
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
                    rg.title = trim(rest.substr(bar2 + 1));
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
