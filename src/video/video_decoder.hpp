#pragma once

#include "core/logger.hpp"
#include "video/nal_inspector.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

struct AVBufferRef;
struct AVCodecContext;
struct AVCodecParserContext;
struct AVFrame;
struct AVPacket;
struct SwsContext;

namespace switchlink {

enum class DecodeStatus {
    FrameReady,
    NeedMoreData,
    Corrupt
};

struct VideoFrameTiming {
    uint16_t frame_id = 0;
    uint64_t received_tick = 0;
    uint64_t decode_started_tick = 0;
};

struct VideoPacketDeleter {
    void operator()(AVPacket* packet) const;
};
using VideoPacket = std::unique_ptr<AVPacket, VideoPacketDeleter>;

struct DecodedFrameNV12 {
    DecodedFrameNV12() = default;
    ~DecodedFrameNV12();

    DecodedFrameNV12(const DecodedFrameNV12&) = delete;
    DecodedFrameNV12& operator=(const DecodedFrameNV12&) = delete;

    void swap(DecodedFrameNV12& other) noexcept;
    void release_hw_frame() noexcept;

    const uint8_t* y_data() const { return y_plane.empty() ? nullptr : y_plane.data(); }
    const uint8_t* uv_data() const { return uv_plane.empty() ? nullptr : uv_plane.data(); }

    int width = 0;
    int height = 0;
    int y_pitch = 0;
    int uv_pitch = 0;
    std::vector<uint8_t> y_plane;
    std::vector<uint8_t> uv_plane;

    // Zero-copy native AV_PIX_FMT_NVTEGRA frame for direct deko3d sampling
    AVFrame* hw_frame = nullptr;

    double decode_ms = 0.0;
    uint16_t steam_frame_id = 0;
    VideoFrameTiming timing;
    uint64_t decoded_tick = 0;
    WireCodec wire_codec = WireCodec::Unknown;
};

class VideoDecoder {
public:
    explicit VideoDecoder(Logger* logger = nullptr);
    ~VideoDecoder();

    VideoDecoder(const VideoDecoder&) = delete;
    VideoDecoder& operator=(const VideoDecoder&) = delete;

    bool init(WireCodec codec, int width = 1280, int height = 720,
              const uint8_t* extradata = nullptr, size_t extradata_size = 0);
    void shutdown();

    static VideoPacket make_packet(const uint8_t* data, size_t size);
    DecodeStatus decode(AVPacket& input, const VideoFrameTiming& timing, DecodedFrameNV12& out_frame,
                        FrameInspection* out_inspect = nullptr);

    bool is_initialized() const { return ctx_ != nullptr; }
    bool is_hardware() const { return hw_active_; }
    const std::string& backend_name() const { return backend_name_; }
    WireCodec configured_codec() const { return configured_codec_; }
    WireCodec detected_wire_codec() const { return last_wire_codec_; }

private:
    bool convert_to_nv12(const AVFrame* src, DecodedFrameNV12& dst);

    Logger* logger_ = nullptr;
    AVCodecContext* ctx_ = nullptr;
    AVCodecParserContext* parser_ = nullptr;
    AVBufferRef* hw_device_ctx_ = nullptr;
    AVPacket* packet_ = nullptr;
    AVFrame* frame_ = nullptr;
    AVFrame* extra_frame_ = nullptr;
    SwsContext* sws_ctx_ = nullptr;
    int sws_src_w_ = 0;
    int sws_src_h_ = 0;
    int sws_src_fmt_ = -1;
    int init_width_ = 1280;
    int init_height_ = 720;

    WireCodec configured_codec_ = WireCodec::Unknown;
    WireCodec last_wire_codec_ = WireCodec::Unknown;
    bool hw_active_ = false;
    std::string backend_name_ = "none";
    uint32_t packets_seen_ = 0;
    uint32_t decode_errors_logged_ = 0;
    bool first_frame_logged_ = false;
    uint32_t frames_decoded_count_ = 0;
    std::vector<uint8_t> active_sps_;
};

} // namespace switchlink
