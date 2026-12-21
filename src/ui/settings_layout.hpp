#pragma once

#include "core/config.hpp"

#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace switchlink::settings {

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
