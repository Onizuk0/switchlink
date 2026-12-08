#include "video/nal_inspector.hpp"

namespace switchlink {

namespace {

bool find_start_code(const uint8_t* data, size_t size, size_t from, size_t& pos, size_t& sc_len) {
    for (size_t i = from; i + 2 < size; ++i) {
        if (data[i] == 0x00 && data[i + 1] == 0x00) {
            if (data[i + 2] == 0x01) {
                pos = i;
                sc_len = 3;
                return true;
            }
            if (i + 3 < size && data[i + 2] == 0x00 && data[i + 3] == 0x01) {
                pos = i;
                sc_len = 4;
                return true;
            }
        }
    }
    return false;
}

} // namespace

FrameInspection NalInspector::inspect_annexb(const uint8_t* data, size_t size) {
    FrameInspection res;
    if (!data || size < 4) {
        return res;
    }

    bool hevc_vps = false, hevc_sps = false, hevc_pps = false, hevc_idr = false;
    bool avc_sps = false, avc_pps = false, avc_idr = false;

    size_t offset = 0;
    size_t pos = 0;
    size_t sc_len = 0;

    while (find_start_code(data, size, offset, pos, sc_len)) {
        const size_t nal_start = pos + sc_len;
        if (nal_start >= size) {
            break;
        }
        ++res.nal_units_count;

        size_t next_pos = size;
        size_t next_sc = 0;
        if (!find_start_code(data, size, nal_start + 1, next_pos, next_sc)) {
            next_pos = size;
        }
        const size_t nal_len = next_pos - nal_start;

        const uint8_t b0 = data[nal_start];
        const bool forbidden_zero = (b0 & 0x80) == 0;

        if (forbidden_zero) {
            if (nal_start + 1 < size) {
                const uint8_t b1 = data[nal_start + 1];
                const uint8_t hevc_type = (b0 >> 1) & 0x3F;
                const uint8_t layer_id = static_cast<uint8_t>(((b0 & 0x01) << 5) | (b1 >> 3));
                const uint8_t tid_plus1 = b1 & 0x07;
                if (layer_id == 0 && tid_plus1 != 0) {
                    if (hevc_type == 32) hevc_vps = true;
                    else if (hevc_type == 33) {
                        hevc_sps = true;
                        if (nal_len <= 512) {
                            res.sps_bytes.assign(data + nal_start, data + nal_start + nal_len);
                        }
                    }
                    else if (hevc_type == 34) hevc_pps = true;
                    else if (hevc_type >= 16 && hevc_type <= 21) hevc_idr = true;
                }
            }

            const uint8_t avc_type = b0 & 0x1F;
            if (avc_type == 7) {
                avc_sps = true;
                if (res.sps_bytes.empty() && nal_len <= 512) {
                    res.sps_bytes.assign(data + nal_start, data + nal_start + nal_len);
                }
            }
            else if (avc_type == 8) avc_pps = true;
            else if (avc_type == 5) avc_idr = true;
        }

        offset = next_pos;
    }

    if ((hevc_sps && hevc_pps) || (hevc_vps && !(avc_sps && avc_pps))) {
        res.detected = WireCodec::HEVC;
        res.has_vps = hevc_vps;
        res.has_sps = hevc_sps;
        res.has_pps = hevc_pps;
        res.is_keyframe = hevc_idr;
    } else if (avc_sps && avc_pps) {
        res.detected = WireCodec::H264;
        res.has_sps = avc_sps;
        res.has_pps = avc_pps;
        res.is_keyframe = avc_idr;
    } else if (hevc_idr && !avc_idr) {
        res.detected = WireCodec::HEVC;
        res.is_keyframe = true;
    } else if (avc_idr && !hevc_idr) {
        res.detected = WireCodec::H264;
        res.is_keyframe = true;
    }

    return res;
}

const char* NalInspector::wire_codec_name(WireCodec c) {
    switch (c) {
        case WireCodec::H264:    return "H.264 (AVC)";
        case WireCodec::HEVC:    return "H.265 (HEVC)";
        case WireCodec::Unknown: return "UNKNOWN";
    }
    return "UNKNOWN";
}

} // namespace switchlink
