#pragma once

#include "core/config.hpp"

#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace switchlink {
enum class SettingsTab {
    Root, App, Game, Handheld, Docked, Network, Language, Volume, Controls, Logs, Update,
    AddApplication, AddGame, RemoveRecent
};
} // namespace switchlink

namespace switchlink::settings {
inline constexpr char kAddToHomeIcon[] = "add_to_home";

struct Tile {
    SettingsTab action;
    const char* label;
    const char* icon;
};

inline std::span<const Tile> tiles(SettingsTab page) {
    using enum SettingsTab;
    static constexpr Tile root[] = {
        {Handheld, "stream_quality", "display-settings"}, {Network, "tab_network", "network-check"},
        {App, "tab_app", "settings"}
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

inline int move_tile(SettingsTab page, int focus, int dx, int dy) {
    const int rows = static_cast<int>(tiles(page).size()) / 3;
    if (rows == 0) return focus;
    return ((focus / 3 + dy + rows) % rows) * 3 + (focus % 3 + dx + 3) % 3;
}

struct Parent { SettingsTab page; int focus; };
inline Parent parent(SettingsTab page, bool game) {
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
