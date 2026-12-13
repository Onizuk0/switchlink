#include "video/video_decoder.hpp"

#include <chrono>
#include <cstdint>
#include <cstring>
#include <limits>
#include <utility>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavutil/buffer.h>
#include <libavutil/error.h>
#include <libavutil/hwcontext.h>
#include <libavutil/log.h>
#include <libavutil/pixdesc.h>
#include <libavutil/pixfmt.h>
#include <libswscale/swscale.h>
}

namespace switchlink {

namespace {

std::string ff_err_str(int errnum) {
    char buf[AV_ERROR_MAX_STRING_SIZE]{};
    av_strerror(errnum, buf, sizeof(buf));
    return std::string(buf);
}

enum AVPixelFormat select_nvtegra_format(AVCodecContext* ctx, const enum AVPixelFormat* pix_fmts) {
    for (const enum AVPixelFormat* p = pix_fmts; *p != AV_PIX_FMT_NONE; ++p) {
        if (*p == AV_PIX_FMT_NVTEGRA) {
            if (ctx) {
                // Keep NVDEC at boost clock (prevent av_nvtegra_dfs_update from downclocking to 180 MHz)
                ctx->framerate = AVRational{1000, 1};
            }
            return *p;
        }
    }
    for (const enum AVPixelFormat* p = pix_fmts; *p != AV_PIX_FMT_NONE; ++p) {
        if (*p == AV_PIX_FMT_YUV420P || *p == AV_PIX_FMT_NV12) {
            return *p;
        }
    }
    return pix_fmts[0];
}

} // namespace

DecodedFrameNV12::~DecodedFrameNV12() {
    release_hw_frame();
}

void DecodedFrameNV12::release_hw_frame() noexcept {
    if (hw_frame) {
        av_frame_free(&hw_frame);
    }
}

void DecodedFrameNV12::swap(DecodedFrameNV12& other) noexcept {
    std::swap(width, other.width);
    std::swap(height, other.height);
    std::swap(y_pitch, other.y_pitch);
    std::swap(uv_pitch, other.uv_pitch);
    std::swap(y_plane, other.y_plane);
    std::swap(uv_plane, other.uv_plane);
    std::swap(hw_frame, other.hw_frame);
    std::swap(decode_ms, other.decode_ms);
    std::swap(steam_frame_id, other.steam_frame_id);
    std::swap(timing, other.timing);
    std::swap(decoded_tick, other.decoded_tick);
    std::swap(wire_codec, other.wire_codec);
}

VideoDecoder::VideoDecoder(Logger* logger) : logger_(logger) {}

VideoDecoder::~VideoDecoder() {
    shutdown();
    if (hw_device_ctx_) {
        av_buffer_unref(&hw_device_ctx_);
    }
}

bool VideoDecoder::init(WireCodec codec, int width, int height,
                        const uint8_t* extradata, size_t extradata_size) {
    shutdown();

    av_log_set_level(AV_LOG_ERROR);

    AVCodecID av_id = AV_CODEC_ID_NONE;
    if (codec == WireCodec::HEVC) {
        av_id = AV_CODEC_ID_HEVC;
    } else if (codec == WireCodec::H264) {
        av_id = AV_CODEC_ID_H264;
    } else {
        if (logger_) logger_->error("VideoDecoder: unsupported codec requested");
        return false;
    }

    const AVCodec* decoder = avcodec_find_decoder(av_id);
    if (!decoder) {
        if (logger_) logger_->error("VideoDecoder: FFmpeg decoder not found for " + std::string(NalInspector::wire_codec_name(codec)));
        return false;
    }

    ctx_ = avcodec_alloc_context3(decoder);
    if (!ctx_) {
        return false;
    }

    const int w = (width > 0) ? width : 1280;
    const int h = (height > 0) ? height : 720;
    init_width_ = w;
    init_height_ = h;
    ctx_->width = w;
    ctx_->height = h;
    ctx_->coded_width = (w + 31) & ~31;
    ctx_->coded_height = (h + 15) & ~15;
    ctx_->framerate = AVRational{1000, 1};
    ctx_->pkt_timebase = AVRational{1, 90000};
    ctx_->flags |= AV_CODEC_FLAG_LOW_DELAY;
    ctx_->flags2 |= AV_CODEC_FLAG2_FAST;

    if (extradata && extradata_size > 0) {
        ctx_->extradata = static_cast<uint8_t*>(av_mallocz(extradata_size + AV_INPUT_BUFFER_PADDING_SIZE));
        if (!ctx_->extradata) {
            shutdown();
            return false;
        }
        std::memcpy(ctx_->extradata, extradata, extradata_size);
        ctx_->extradata_size = static_cast<int>(extradata_size);
    }

    hw_active_ = false;
    backend_name_ = "FFmpeg CPU (SW)";

    if (!hw_device_ctx_) {
        av_hwdevice_ctx_create(&hw_device_ctx_, AV_HWDEVICE_TYPE_NVTEGRA, nullptr, nullptr, 0);
    }
    if (hw_device_ctx_) {
        ctx_->hw_device_ctx = av_buffer_ref(hw_device_ctx_);
        ctx_->get_format = select_nvtegra_format;
        ctx_->extra_hw_frames = 8;
        ctx_->thread_count = 1;
        hw_active_ = true;
        backend_name_ = "Tegra NVDEC + deko3d";
        if (logger_) {
            logger_->info("VideoDecoder: NVTEGRA zero-copy decoder initialized for " +
                          std::string(NalInspector::wire_codec_name(codec)) +
                          " (" + std::to_string(w) + "x" + std::to_string(h) + ")");
        }
    } else {
        if (logger_) logger_->warn("VideoDecoder: NVTEGRA init failed, falling back to CPU decode");
        ctx_->thread_count = 3;
        ctx_->thread_type = FF_THREAD_SLICE;
    }

    ctx_->flags |= AV_CODEC_FLAG_COPY_OPAQUE;
    if (avcodec_open2(ctx_, decoder, nullptr) < 0) {
        if (logger_) logger_->error("VideoDecoder: avcodec_open2 failed");
        shutdown();
        return false;
    }

    parser_ = av_parser_init(av_id);
    if (parser_) {
        parser_->flags |= PARSER_FLAG_COMPLETE_FRAMES;
    }

    packet_ = av_packet_alloc();
    frame_ = av_frame_alloc();
    extra_frame_ = av_frame_alloc();
    if (!packet_ || !frame_ || !extra_frame_) {
        shutdown();
        return false;
    }

    configured_codec_ = codec;
    last_wire_codec_ = WireCodec::Unknown;
    packets_seen_ = 0;
    decode_errors_logged_ = 0;
    first_frame_logged_ = false;
    frames_decoded_count_ = 0;
    active_sps_.clear();
    return true;
}

void VideoDecoder::shutdown() {
    if (sws_ctx_) {
        sws_freeContext(sws_ctx_);
        sws_ctx_ = nullptr;
    }
    sws_src_w_ = 0;
    sws_src_h_ = 0;
    sws_src_fmt_ = -1;

    if (extra_frame_) {
        av_frame_free(&extra_frame_);
    }
    if (frame_) {
        av_frame_free(&frame_);
    }
    if (packet_) {
        av_packet_free(&packet_);
    }
    if (parser_) {
        av_parser_close(parser_);
        parser_ = nullptr;
    }
    if (ctx_) {
        avcodec_free_context(&ctx_);
    }
    // Keep hw_device_ctx_ alive for the lifetime of VideoDecoder so switch-ffmpeg
    // never triggers free_driver_fds() (mmuExit / nvExit) while deko3d is active.
    configured_codec_ = WireCodec::Unknown;
    hw_active_ = false;
    backend_name_ = "none";
    active_sps_.clear();
}

void VideoPacketDeleter::operator()(AVPacket* packet) const {
    av_packet_free(&packet);
}

VideoPacket VideoDecoder::make_packet(const uint8_t* data, size_t size) {
    if (size == 0 || size > static_cast<size_t>(std::numeric_limits<int>::max())) return {};
    VideoPacket packet(av_packet_alloc());
    if (!packet || av_new_packet(packet.get(), static_cast<int>(size)) < 0) return {};
    std::memcpy(packet->data, data, size);
    return packet;
}

DecodeStatus VideoDecoder::decode(AVPacket& input, const VideoFrameTiming& timing,
                                  DecodedFrameNV12& out_frame, FrameInspection* out_inspect) {
    const auto* data = input.data;
    const size_t size = static_cast<size_t>(input.size);
    if (!ctx_ || !data || size == 0) {
        return DecodeStatus::NeedMoreData;
    }

    FrameInspection insp = NalInspector::inspect_annexb(data, size);

    if (insp.has_sps && !insp.sps_bytes.empty()) {
        if (active_sps_.empty()) {
            active_sps_ = insp.sps_bytes;
        } else if (active_sps_ != insp.sps_bytes) {
            active_sps_ = insp.sps_bytes;
            if (logger_) {
                logger_->info("VideoDecoder: In-band SPS changed (handled natively by FFmpeg NVTEGRA)");
            }
        }
    }

    ++packets_seen_;
    if (insp.detected != WireCodec::Unknown) {
        last_wire_codec_ = insp.detected;
    }
    if (out_inspect) {
        *out_inspect = insp;
    }

    if (packets_seen_ <= 5 && logger_) {
        logger_->info("VideoDecoder packet#" + std::to_string(packets_seen_) +
                      ": size=" + std::to_string(size) +
                      " nal_count=" + std::to_string(insp.nal_units_count) +
                      " detected=" + NalInspector::wire_codec_name(insp.detected) +
                      " vps=" + std::to_string(insp.has_vps) +
                      " sps=" + std::to_string(insp.has_sps) +
                      " pps=" + std::to_string(insp.has_pps) +
                      " idr=" + std::to_string(insp.is_keyframe));
    }

    const auto t0 = std::chrono::steady_clock::now();

    const uint8_t* send_ptr = data;
    int send_size = static_cast<int>(size);

    if (parser_) {
        uint8_t* parsed_data = nullptr;
        int parsed_size = 0;
        const int consumed = av_parser_parse2(
            parser_, ctx_,
            &parsed_data, &parsed_size,
            data, static_cast<int>(size),
            AV_NOPTS_VALUE, AV_NOPTS_VALUE, 0
        );
        if (consumed != static_cast<int>(size)) {
            return DecodeStatus::Corrupt;
        }
        if (!parsed_data || parsed_size <= 0) {
            return DecodeStatus::NeedMoreData;
        }
        send_ptr = parsed_data;
        send_size = parsed_size;
    }

    AVPacket* packet = &input;
    if (send_ptr != input.data || send_size != input.size) {
        if (av_new_packet(packet_, send_size) < 0) return DecodeStatus::Corrupt;
        std::memcpy(packet_->data, send_ptr, static_cast<size_t>(send_size));
        packet = packet_;
    }
    packet->opaque_ref = av_buffer_alloc(sizeof(timing));
    if (!packet->opaque_ref) {
        if (packet == packet_) av_packet_unref(packet_);
        return DecodeStatus::Corrupt;
    }
    std::memcpy(packet->opaque_ref->data, &timing, sizeof(timing));

    int send_ret = avcodec_send_packet(ctx_, packet);
    if (send_ret == AVERROR(EAGAIN)) {
        av_frame_unref(frame_);
        while (avcodec_receive_frame(ctx_, frame_) == 0) {
            av_frame_unref(frame_);
        }
        send_ret = avcodec_send_packet(ctx_, packet);
    }
    if (packet == packet_) av_packet_unref(packet_);
    if (send_ret < 0) {
        if (logger_ && decode_errors_logged_ < 10) {
            ++decode_errors_logged_;
            logger_->warn("VideoDecoder: avcodec_send_packet failed: " + ff_err_str(send_ret));
        }
        return DecodeStatus::Corrupt;
    }

    int recv = avcodec_receive_frame(ctx_, frame_);
    if (recv == AVERROR(EAGAIN)) {
        return DecodeStatus::NeedMoreData;
    }
    if (recv < 0) {
        if (logger_ && decode_errors_logged_ < 10) {
            ++decode_errors_logged_;
            logger_->warn("VideoDecoder: avcodec_receive_frame failed: " + ff_err_str(recv));
        }
        return DecodeStatus::Corrupt;
    }

    if (extra_frame_) {
        while (avcodec_receive_frame(ctx_, extra_frame_) == 0) {
            av_frame_unref(frame_);
            av_frame_move_ref(frame_, extra_frame_);
        }
    }

    if ((frame_->flags & AV_FRAME_FLAG_CORRUPT) != 0 || frame_->decode_error_flags != 0) {
        if (logger_ && decode_errors_logged_ < 10) {
            ++decode_errors_logged_;
            logger_->warn("VideoDecoder: corrupt frame flagged by decoder, requesting keyframe");
        }
        av_frame_unref(frame_);
        return DecodeStatus::Corrupt;
    }

    out_frame.timing = {};
    if (frame_->opaque_ref && frame_->opaque_ref->size == sizeof(VideoFrameTiming)) {
        std::memcpy(&out_frame.timing, frame_->opaque_ref->data, sizeof(out_frame.timing));
    }
    bool ok = false;
    const bool is_nvtegra = (frame_->format == AV_PIX_FMT_NVTEGRA && frame_->hw_frames_ctx != nullptr);
    if (is_nvtegra) {
        if (!out_frame.hw_frame) {
            out_frame.hw_frame = av_frame_alloc();
        }
        if (out_frame.hw_frame) {
            av_frame_unref(out_frame.hw_frame);
            av_frame_move_ref(out_frame.hw_frame, frame_);
            out_frame.width = out_frame.hw_frame->width;
            out_frame.height = out_frame.hw_frame->height;
            out_frame.y_pitch = out_frame.hw_frame->linesize[0];
            out_frame.uv_pitch = out_frame.hw_frame->linesize[1];
            ok = true;
        }
    } else {
        out_frame.release_hw_frame();
        ok = convert_to_nv12(frame_, out_frame);
        av_frame_unref(frame_);
    }

    const auto t1 = std::chrono::steady_clock::now();
    const double total_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();

    ++frames_decoded_count_;
    if ((!first_frame_logged_ || frames_decoded_count_ <= 5 || (frames_decoded_count_ % 300 == 0)) && ok && logger_) {
        first_frame_logged_ = true;
        logger_->info("VideoDecoder: frame#" + std::to_string(frames_decoded_count_) + " decoded " +
                      std::to_string(out_frame.width) + "x" + std::to_string(out_frame.height) +
                      (is_nvtegra ? " zero_copy=NVTEGRA_DEKO" : " path=SW_NV12") +
                      " nvdec=" + std::to_string(static_cast<int>(total_ms * 10.0) / 10.0).substr(0, 5) + "ms" +
                      " wire=" + NalInspector::wire_codec_name(last_wire_codec_));
    }

    if (!ok) {
        return DecodeStatus::Corrupt;
    }

    out_frame.decode_ms = total_ms;
    out_frame.wire_codec = (last_wire_codec_ != WireCodec::Unknown) ? last_wire_codec_ : configured_codec_;
    return DecodeStatus::FrameReady;
}

bool VideoDecoder::convert_to_nv12(const AVFrame* src, DecodedFrameNV12& dst) {
    const int w = src->width;
    const int h = src->height;
    if (w <= 0 || h <= 0) {
        return false;
    }

    dst.width = w;
    dst.height = h;
    dst.y_pitch = w;
    dst.uv_pitch = w;
    dst.y_plane.resize(static_cast<size_t>(w) * static_cast<size_t>(h));
    dst.uv_plane.resize(static_cast<size_t>(w) * static_cast<size_t>((h + 1) / 2));

    if (src->format == AV_PIX_FMT_NV12) {
        for (int row = 0; row < h; ++row) {
            std::memcpy(dst.y_plane.data() + static_cast<size_t>(row) * w,
                        src->data[0] + static_cast<size_t>(row) * src->linesize[0],
                        static_cast<size_t>(w));
        }
        const int uv_h = (h + 1) / 2;
        for (int row = 0; row < uv_h; ++row) {
            std::memcpy(dst.uv_plane.data() + static_cast<size_t>(row) * w,
                        src->data[1] + static_cast<size_t>(row) * src->linesize[1],
                        static_cast<size_t>(w));
        }
        return true;
    }

    if (!sws_ctx_ || sws_src_w_ != w || sws_src_h_ != h || sws_src_fmt_ != src->format) {
        if (sws_ctx_) {
            sws_freeContext(sws_ctx_);
        }
        sws_ctx_ = sws_getContext(
            w, h, static_cast<AVPixelFormat>(src->format),
            w, h, AV_PIX_FMT_NV12,
            SWS_FAST_BILINEAR, nullptr, nullptr, nullptr
        );
        if (!sws_ctx_) {
            return false;
        }
        sws_src_w_ = w;
        sws_src_h_ = h;
        sws_src_fmt_ = src->format;
    }

    uint8_t* dst_data[4] = { dst.y_plane.data(), dst.uv_plane.data(), nullptr, nullptr };
    int dst_linesize[4] = { dst.y_pitch, dst.uv_pitch, 0, 0 };
    sws_scale(sws_ctx_, src->data, src->linesize, 0, h, dst_data, dst_linesize);
    return true;
}

} // namespace switchlink
