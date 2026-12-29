#pragma once

#include "core/config.hpp"
#include "core/routes.hpp"

#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace switchlink {
enum class SettingsTab {
    Root, App, Game, Handheld, Docked, Network, Language, Volume, Controls, Logs, Update,
    About, Bridge, BridgePair, AddApplication, AddGame, RemoveRecent
};
} // namespace switchlink

namespace switchlink::settings {
inline constexpr int kBridgeRow = 6;
inline constexpr char kAddToHomeIcon[] = "add_to_home";

struct Tile {
    SettingsTab action;
    const char* label;
    const char* icon;
};

inline std::span<const Tile> tiles(SettingsTab page) {
    using enum SettingsTab;
    static constexpr Tile root[] = {
        {Handheld, "stream_quality", "display-settings"}, {Network, "tab_network", "wifi-4-bar"},
        {App, "tab_app", "settings"}, {About, "about_title", "info"}
    };
    static constexpr Tile app[] = {
        {Language, "row_language", "language"}, {Volume, "volume_title", "sound"},
        {Controls, "controls_title", "controller"}, {AddApplication, "app_shortcut_tile", kAddToHomeIcon},
        {Logs, "row_clear_log", "delete"}, {Update, "row_update", "update"}
    };
    static constexpr Tile game[] = {
        {Handheld, "stream_quality", "display-settings"}, {AddGame, "game_shortcut_tile", kAddToHomeIcon},
        {RemoveRecent, "remove_recent", "delete"}
    };
    if (page == Root) return root;
    if (page == App) return app;
    if (page == Game) return game;
    return {};
}

inline bool quality(SettingsTab page) {
    return page == SettingsTab::Handheld || page == SettingsTab::Docked;
}

inline int columns(SettingsTab page) { return page == SettingsTab::Root ? 4 : 3; }

inline int move_tile(SettingsTab page, int focus, int dx, int dy) {
    const int cols = columns(page);
    const int rows = static_cast<int>(tiles(page).size()) / cols;
    if (rows == 0) return focus;
    return ((focus / cols + dy + rows) % rows) * cols + (focus % cols + dx + cols) % cols;
}

struct Parent { SettingsTab page; int focus; };
inline Parent parent(SettingsTab page, bool game) {
    if (page == SettingsTab::Bridge) return {SettingsTab::Network, kBridgeRow};
    if (page == SettingsTab::BridgePair) return {SettingsTab::Bridge, 0};
    if (quality(page) && game) return {SettingsTab::Game, 0};
    if (page == SettingsTab::Docked) page = SettingsTab::Handheld;
    for (auto group : {SettingsTab::Root, SettingsTab::App}) {
        int index = 0;
        for (const auto& tile : tiles(group)) {
            if (tile.action == page) return {group, index};
            ++index;
        }
    }
    return {SettingsTab::Root, 0};
}


inline bool bridge_page(SettingsTab page) {
    return page == SettingsTab::Bridge || page == SettingsTab::BridgePair;
}

// Discovery can reorder the saved list. Anchor the carousel by Steam ID,
// without changing the PC used for normal launches while browsing.
struct BridgeSelection {
    const SavedHost* host{};
    int index{}, count{};
};

inline BridgeSelection bridge_selection(const AppConfig& config, const Routes& routes,
                                        bool pairing, uint64_t preferred, int step = 0) {
    std::vector<const SavedHost*> candidates;
    int index = 0;
    for (const auto& host : config.saved_hosts) {
        if (!host.client_id || !host.paired || host.port == 27047 || host.ip.empty() ||
            config.forgotten_host_ids.contains(host.client_id) ||
            routes.get(host.client_id).linked == pairing) continue;
        if (host.client_id == preferred) index = static_cast<int>(candidates.size());
        candidates.push_back(&host);
    }
    const int count = static_cast<int>(candidates.size());
    if (!count) return {};
    index = (index + step + count) % count;
    return {candidates[index], index, count};
}

inline const char* warning_key(const StreamProfile& profile, std::string_view description) {
    const bool high_bitrate = profile.bitrate_kbps > AppConfig::kRecommendedMaxBitrateKbps;
    const bool supersampled_tv = profile.resolution == StreamResolution::Res1440p;
    if (description == "desc_resolution" && supersampled_tv) return "warn_resolution";
    if (description == "desc_bitrate" && high_bitrate) return "warn_bitrate";
    if (description == "desc_fps") {
        if (supersampled_tv) return "warn_fps_1440";
        if (profile.fps > 60) return "warn_fps";
    }
    return nullptr;
}

// Prefer word boundaries, but also wrap unspaced CJK text and long paths
// without splitting a UTF-8 code point.
template<class Measure>
std::vector<std::string> wrap(const std::string& text, int width, Measure measure) {
    std::vector<std::string> lines;
    std::istringstream words(text);
    std::string line, word;
    while (words >> word) {
        std::string candidate = line.empty() ? word : line + " " + word;
        if (measure(candidate) <= width) {
            line = std::move(candidate);
            continue;
        }
        if (!line.empty()) {
            lines.push_back(std::move(line));
            line.clear();
        }
        if (measure(word) <= width) {
            line = word;
            continue;
        }
        for (std::size_t pos = 0; pos < word.size();) {
            std::size_t next = pos + 1;
            while (next < word.size() && (static_cast<unsigned char>(word[next]) & 0xc0) == 0x80) ++next;
            const auto glyph = word.substr(pos, next - pos);
            if (!line.empty() && measure(line + glyph) > width) {
                lines.push_back(std::move(line));
                line.clear();
            }
            line += glyph;
            pos = next;
        }
    }
    if (!line.empty()) lines.push_back(std::move(line));
    return lines;
}

} // namespace switchlink::settings
