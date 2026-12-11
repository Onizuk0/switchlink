#pragma once

#include <atomic>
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
    static std::string cover_cache_path(uint64_t game_id);
    static bool ensure_cover_cached(uint64_t game_id, const std::atomic<bool>& cancelled);
    static bool load_and_decode_cover(uint64_t game_id, int target_w, int target_h, DecodedCoverRGBA& out);
};

} // namespace switchlink
