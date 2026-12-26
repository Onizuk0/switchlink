#pragma once

#include "core/cover_loader.hpp"
#include "core/config.hpp"
#include <string_view>

namespace switchlink::game_icon {
struct Art {
    int native_size = 0;
    std::vector<uint8_t> jpeg;
    const char* source = "none";
    size_t transparent_pixels = 0;
    size_t partial_alpha_pixels = 0;
    IconBackground color = IconBackground::White;
};

struct Source {
    DecodedCoverRGBA image;
    const char* origin = "none";
    int width = 0, height = 0;
};
// Index 0 is the recommended background. The other entries are explicit RGB choices.
struct Palette {
    static constexpr int capacity = 6;
    std::array<IconBackground, capacity> colors{IconBackground::White};
    int count = 1;
};
Palette analyze(const DecodedCoverRGBA& image);
inline IconBackground accent(const DecodedCoverRGBA& image) { return analyze(image).colors[0]; }
Source load_file(const std::string& path);
Source best_source(const RecentGame& target, const std::atomic<bool>& cancel, int current_size = 0);
Art render(const Source& source, std::span<const uint8_t> badge, IconBackground background);
std::string asset_hash(std::string_view json, std::string_view key);
DecodedCoverRGBA decode(std::span<const uint8_t> bytes);
std::vector<uint8_t> compose(const DecodedCoverRGBA& image, std::span<const uint8_t> badge,
                             IconBackground background = IconBackground::White);
struct StreamIcon {
    uint64_t host, game;
    uint32_t side;
    std::vector<uint8_t> bytes;
};
DecodedCoverRGBA decode_stream(uint32_t side, std::span<const uint8_t> bytes);
bool store_stream(const StreamIcon& icon);
bool has_better_stream_icon(const GameShortcut& entry);
Art fetch(const RecentGame& target, int current_size, std::span<const uint8_t> badge, const std::atomic<bool>& cancel,
          IconBackground background = IconBackground::Accent, bool repaint = false);
} // namespace switchlink::game_icon
