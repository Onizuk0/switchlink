#pragma once

#include <atomic>
#include <span>
#include <cstdint>
#include <string>
#include <vector>

namespace switchlink {

struct DecodedCoverRGBA {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> pixels;
};

class CoverLoader {
public:
    static bool download(const std::string& url, std::vector<uint8_t>& out, const std::atomic<bool>& cancelled);
    static bool decode_jpeg(std::span<const uint8_t> jpeg, DecodedCoverRGBA& out, bool square = false, bool original = false);
    static std::string cover_cache_path(uint64_t game_id);
    static bool ensure_cover_cached(uint64_t game_id, const std::atomic<bool>& cancelled);
    static constexpr int capsule_width = 616;
    static constexpr int capsule_height = 353;
    static bool load_and_decode_cover(uint64_t game_id, DecodedCoverRGBA& out);
};

} // namespace switchlink
