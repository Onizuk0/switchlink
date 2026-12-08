#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace switchlink {

enum class WireCodec {
    Unknown,
    H264,
    HEVC
};

struct FrameInspection {
    WireCodec detected = WireCodec::Unknown;
    bool has_vps = false;
    bool has_sps = false;
    bool has_pps = false;
    bool is_keyframe = false;
    size_t nal_units_count = 0;
    std::vector<uint8_t> sps_bytes;
};

class NalInspector {
public:
    static FrameInspection inspect_annexb(const uint8_t* data, size_t size);
    static const char* wire_codec_name(WireCodec c);
};

} // namespace switchlink
