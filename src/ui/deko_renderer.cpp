#include "ui/deko_renderer.hpp"

#include <switch.h>

#include <algorithm>
#include <cmath>
#include <cstring>

extern "C" {
#include <libavutil/buffer.h>
#include <libavutil/frame.h>
#include <libavutil/hwcontext.h>
#include <libavutil/hwcontext_nvtegra.h>
#include <libavutil/nvtegra.h>

extern const unsigned char sl_quad_vert[];
extern const size_t sl_quad_vert_size;
extern const unsigned char sl_quad_frag[];
extern const size_t sl_quad_frag_size;
}

namespace switchlink {

namespace {

constexpr uint32_t kLogicalW = 1280;
constexpr uint32_t kLogicalH = 720;
constexpr uint32_t kCodeMemBytes = 131072;

uint32_t align_up(uint32_t n, uint32_t alignment) {
    return (n + alignment - 1u) & ~(alignment - 1u);
}

struct NvSurfaceDesc {
    void* base = nullptr;
    size_t size = 0;
    uint32_t handle = 0;
    uint32_t pitch = 0;
    uint32_t storage_h = 0;
    size_t offsets[2]{};
    AVBufferRef* map_ref = nullptr;
    AVBufferRef* frames_ref = nullptr;
};

bool describe_nvtegra_surface(const AVFrame* frame, NvSurfaceDesc& out) {
    if (!frame || frame->format != AV_PIX_FMT_NVTEGRA || !frame->hw_frames_ctx || !frame->buf[0] ||
        frame->buf[0]->size < sizeof(AVNVTegraFrame) || frame->width <= 0 || frame->height <= 0 ||
        (frame->width & 1) || (frame->height & 1) || frame->width > 2560 || frame->height > 1440) {
        return false;
    }
    const auto* ctx = reinterpret_cast<const AVHWFramesContext*>(frame->hw_frames_ctx->data);
    const auto* hw = reinterpret_cast<const AVNVTegraFrame*>(frame->buf[0]->data);
    if (!ctx || ctx->sw_format != AV_PIX_FMT_NV12 || !hw->map_ref ||
        hw->map_ref->size < sizeof(AVNVTegraMap) || ctx->width < frame->width ||
        ctx->height < frame->height || ctx->width > 4096 || ctx->height > 2176) {
        return false;
    }
    auto* map = reinterpret_cast<AVNVTegraMap*>(hw->map_ref->data);
    const uintptr_t base = reinterpret_cast<uintptr_t>(av_nvtegra_map_get_addr(map));
    const size_t size = av_nvtegra_map_get_size(map);
    const uint32_t pitch = (static_cast<uint32_t>(ctx->width) + 63u) & ~63u;
    const uint32_t storage_h = (static_cast<uint32_t>(ctx->height) + 31u) & ~31u;
    const size_t luma = static_cast<size_t>(pitch) * storage_h;
    const size_t chroma = luma / 2u;
    if (map->is_linear || !base || (base & 4095u) || !size || (size & 4095u) ||
        size > 128u * 1024u * 1024u || frame->linesize[0] != static_cast<int>(pitch) ||
        frame->linesize[1] != static_cast<int>(pitch) ||
        reinterpret_cast<uintptr_t>(frame->data[0]) != base ||
        reinterpret_cast<uintptr_t>(frame->data[1]) < base ||
        static_cast<size_t>(reinterpret_cast<uintptr_t>(frame->data[1]) - base) != luma ||
        luma > size || chroma > size - luma) {
        return false;
    }
    out.base = reinterpret_cast<void*>(base);
    out.size = size;
    out.handle = av_nvtegra_map_get_handle(map);
    out.pitch = pitch;
    out.storage_h = storage_h;
    out.offsets[0] = 0;
    out.offsets[1] = luma;
    out.map_ref = hw->map_ref;
    out.frames_ref = frame->hw_frames_ctx;
    return true;
}

bool make_nvtegra_layout(DkDevice device, const NvSurfaceDesc& s, uint32_t plane, DkImageLayout& layout) {
    if (plane > 1) return false;
    DkImageLayoutMaker maker;
    dkImageLayoutMakerDefaults(&maker, device);
    maker.flags = DkImageFlags_UsageVideo | DkImageFlags_CustomTileSize;
    maker.tileSize = DkTileSize_TwoGobs;
    maker.format = plane ? DkImageFormat_RG8_Unorm : DkImageFormat_R8_Unorm;
    maker.dimensions[0] = s.pitch / (plane ? 2u : 1u);
    maker.dimensions[1] = s.storage_h / (plane ? 2u : 1u);
    dkImageLayoutInitialize(&layout, &maker);
    const size_t limit = plane ? (s.size - s.offsets[1]) : s.offsets[1];
    const uint32_t align = dkImageLayoutGetAlignment(&layout);
    return align != 0 && (s.offsets[plane] % align) == 0 && dkImageLayoutGetSize(&layout) <= limit;
}

} // namespace

DekoRenderer::~DekoRenderer() {
    shutdown();
}

DkMemBlock DekoRenderer::alloc_mem(uint32_t bytes, uint32_t flags, void* storage) {
    DkMemBlockMaker maker;
    dkMemBlockMakerDefaults(&maker, device_, bytes);
    maker.flags = flags;
    maker.storage = storage;
    return dkMemBlockCreate(&maker);
}

bool DekoRenderer::load_shader(DkShader& out, const unsigned char* code, size_t size, uint32_t offset) {
    if (!code_mem_ || !code || size == 0 || offset + size > kCodeMemBytes) {
        return false;
    }
    std::memcpy(static_cast<uint8_t*>(dkMemBlockGetCpuAddr(code_mem_)) + offset, code, size);
    DkShaderMaker maker;
    dkShaderMakerDefaults(&maker, code_mem_, offset);
    dkShaderInitialize(&out, &maker);
    return dkShaderIsValid(&out);
}

bool DekoRenderer::init(Logger& logger) {
    shutdown();
    logger_ = &logger;

    DkDeviceMaker dev_maker;
    dkDeviceMakerDefaults(&dev_maker);
    device_ = dkDeviceCreate(&dev_maker);
    if (!device_) {
        logger_->error("DekoRenderer: dkDeviceCreate failed");
        return false;
    }

    DkQueueMaker q_maker;
    dkQueueMakerDefaults(&q_maker, device_);
    q_maker.flags = DkQueueFlags_Graphics;
    queue_ = dkQueueCreate(&q_maker);
    if (!queue_) {
        logger_->error("DekoRenderer: dkQueueCreate failed");
        shutdown();
        return false;
    }

    DkImageLayoutMaker fb_maker;
    dkImageLayoutMakerDefaults(&fb_maker, device_);
    fb_maker.format = DkImageFormat_RGBA8_Unorm;
    fb_maker.dimensions[0] = 1920;
    fb_maker.dimensions[1] = 1080;
    fb_maker.flags = DkImageFlags_UsageRender | DkImageFlags_UsagePresent;
    DkImageLayout fb_layout;
    dkImageLayoutInitialize(&fb_layout, &fb_maker);
    const uint32_t fb_size = align_up(dkImageLayoutGetSize(&fb_layout), dkImageLayoutGetAlignment(&fb_layout));

    fb_mem_ = alloc_mem(align_up(fb_size * 2u, DK_MEMBLOCK_ALIGNMENT),
                        DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image);
    if (!fb_mem_) {
        logger_->error("DekoRenderer: framebuffer memory alloc failed");
        shutdown();
        return false;
    }

    const DkImage* sw_images[2];
    for (uint32_t i = 0; i < 2; ++i) {
        dkImageInitialize(&outputs_[i], &fb_layout, fb_mem_, i * fb_size);
        sw_images[i] = &outputs_[i];
    }

    DkSwapchainMaker sw_maker;
    dkSwapchainMakerDefaults(&sw_maker, device_, nwindowGetDefault(), sw_images, 2);
    swapchain_ = dkSwapchainCreate(&sw_maker);
    if (!swapchain_) {
        logger_->error("DekoRenderer: dkSwapchainCreate failed");
        shutdown();
        return false;
    }

    output_h_ = (appletGetOperationMode() == AppletOperationMode_Console) ? 1080u : 720u;
    output_w_ = (output_h_ * 16u) / 9u;
    dkSwapchainSetCrop(swapchain_, 0, 0, output_w_, output_h_);

    code_mem_ = alloc_mem(kCodeMemBytes,
                          DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached | DkMemBlockFlags_Code);
    const uint32_t frag_off = align_up(static_cast<uint32_t>(sl_quad_vert_size), DK_SHADER_CODE_ALIGNMENT);
    if (!code_mem_ ||
        !load_shader(vert_shader_, sl_quad_vert, sl_quad_vert_size, 0) ||
        !load_shader(frag_shader_, sl_quad_frag, sl_quad_frag_size, frag_off)) {
        logger_->error("DekoRenderer: shader initialization failed");
        shutdown();
        return false;
    }

    for (uint32_t i = 0; i < kBatches; ++i) {
        Batch& b = batches_[i];
        b.cmd_mem = alloc_mem(kCommandBytes, DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached);
        b.data_mem = alloc_mem(kDataBytes, DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached);
        b.timing_mem = alloc_mem(4096u, DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuUncached);
        DkCmdBufMaker cb_maker;
        dkCmdBufMakerDefaults(&cb_maker, device_);
        b.cmdbuf = dkCmdBufCreate(&cb_maker);
        if (!b.cmd_mem || !b.data_mem || !b.timing_mem || !b.cmdbuf) {
            logger_->error("DekoRenderer: batch allocation failed");
            shutdown();
            return false;
        }
    }
    static_vram_bytes_ = static_cast<uint64_t>(align_up(fb_size * 2u, DK_MEMBLOCK_ALIGNMENT)) +
                         kCodeMemBytes + kBatches * (kCommandBytes + kDataBytes + 4096u);

    logger_->info("DekoRenderer initialized (zero-copy NVTEGRA + Lanczos2, output=" +
                  std::to_string(output_w_) + "x" + std::to_string(output_h_) + ")");
    return true;
}

void DekoRenderer::release_import_group_idle() {
    if (queue_) {
        dkQueueWaitIdle(queue_);
    }
    for (uint32_t i = 0; i < kBatches; ++i) {
        for (auto*& frame : batches_[i].pinned_video) av_frame_free(&frame);
    }
    for (auto& e : imported_maps_) {
        if (e.mem) dkMemBlockDestroy(e.mem);
        if (e.map_ref) av_buffer_unref(&e.map_ref);
    }
    imported_maps_.clear();
    if (import_frames_ref_) {
        av_buffer_unref(&import_frames_ref_);
    }
    import_frames_data_ = nullptr;
}

void DekoRenderer::clear_video_cache() {
    release_import_group_idle();
}

void DekoRenderer::shutdown() {
    if (queue_) {
        dkQueueWaitIdle(queue_);
    }
    release_import_group_idle();
    for (uint32_t i = 0; i < kBatches; ++i) {
        Batch& b = batches_[i];
        for (auto*& frame : b.pinned_video) av_frame_free(&frame);
        for (DkMemBlock m : b.retired_mem) {
            if (m) dkMemBlockDestroy(m);
        }
        b.retired_mem.clear();
        for (AVBufferRef* buf : b.retired_bufs) {
            if (buf) av_buffer_unref(&buf);
        }
        b.retired_bufs.clear();
        if (b.cmdbuf) { dkCmdBufDestroy(b.cmdbuf); b.cmdbuf = nullptr; }
        if (b.timing_mem) { dkMemBlockDestroy(b.timing_mem); b.timing_mem = nullptr; }
        if (b.data_mem) { dkMemBlockDestroy(b.data_mem); b.data_mem = nullptr; }
        if (b.cmd_mem) { dkMemBlockDestroy(b.cmd_mem); b.cmd_mem = nullptr; }
        b.submitted = false;
    }
    if (swapchain_) { dkSwapchainDestroy(swapchain_); swapchain_ = nullptr; }
    if (fb_mem_) { dkMemBlockDestroy(fb_mem_); fb_mem_ = nullptr; }
    if (code_mem_) { dkMemBlockDestroy(code_mem_); code_mem_ = nullptr; }
    if (queue_) { dkQueueDestroy(queue_); queue_ = nullptr; }
    if (device_) { dkDeviceDestroy(device_); device_ = nullptr; }
    recording_ = false;
    logged_first_import_ = false;
}

bool DekoRenderer::begin_frame(uint8_t bg_r, uint8_t bg_g, uint8_t bg_b) {
    if (!device_ || !queue_ || !swapchain_ || recording_) {
        return false;
    }

    const uint32_t target_h = (appletGetOperationMode() == AppletOperationMode_Console) ? 1080u : 720u;
    if (target_h != output_h_) {
        output_h_ = target_h;
        output_w_ = (output_h_ * 16u) / 9u;
        dkSwapchainSetCrop(swapchain_, 0, 0, output_w_, output_h_);
    }

    const uint64_t wait_t0 = armGetSystemTick();
    Batch& b = batches_[batch_idx_];
    if (b.submitted) {
        dkFenceWait(&b.done, -1);
        b.submitted = false;
        if (b.timing_mem) {
            const auto* q = static_cast<const volatile uint64_t*>(dkMemBlockGetCpuAddr(b.timing_mem));
            const uint64_t ts0 = q[1];
            const uint64_t ts1 = q[3];
            if (ts0 != 0 && ts1 >= ts0) {
                const double sample_ms = static_cast<double>(dkTimestampToNs(ts1 - ts0)) / 1000000.0;
                last_gpu_ms_ = (last_gpu_ms_ > 0.0) ? (last_gpu_ms_ * 0.8 + sample_ms * 0.2) : sample_ms;
            }
        }
    }
    for (auto* frame : b.pinned_video) {
        if (frame) av_frame_unref(frame);
    }
    for (DkMemBlock m : b.retired_mem) {
        if (m) dkMemBlockDestroy(m);
    }
    b.retired_mem.clear();
    for (AVBufferRef* buf : b.retired_bufs) {
        if (buf) av_buffer_unref(&buf);
    }
    b.retired_bufs.clear();

    b.quads = 0;
    b.descriptors = 0;
    dkCmdBufClear(b.cmdbuf);
    dkCmdBufAddMemory(b.cmdbuf, b.cmd_mem, 0, kCommandBytes);

    dkSwapchainAcquireImage(swapchain_, &current_slot_, &b.available);
    last_vsync_wait_ms_ = static_cast<double>(armTicksToNs(armGetSystemTick() - wait_t0)) / 1000000.0;
    dkCmdBufWaitFence(b.cmdbuf, &b.available);
    if (b.timing_mem) {
        std::memset(dkMemBlockGetCpuAddr(b.timing_mem), 0, 32);
        dkCmdBufReportCounter(b.cmdbuf, DkCounter_TimestampPipelineTop, dkMemBlockGetGpuAddr(b.timing_mem));
    }
    dkCmdBufBarrier(b.cmdbuf, DkBarrier_Full,
                    DkInvalidateFlags_L2Cache | DkInvalidateFlags_Image |
                    DkInvalidateFlags_Descriptors | DkInvalidateFlags_Shader);

    DkImageView rt_view;
    dkImageViewDefaults(&rt_view, &outputs_[current_slot_]);
    dkCmdBufBindRenderTarget(b.cmdbuf, &rt_view, nullptr);
    dkCmdBufClearColorFloat(b.cmdbuf, 0, DkColorMask_RGBA,
                            bg_r / 255.0f, bg_g / 255.0f, bg_b / 255.0f, 1.0f);

    DkViewport vp = {0.0f, 0.0f, static_cast<float>(output_w_), static_cast<float>(output_h_), 0.0f, 1.0f};
    DkScissor sc = {0u, 0u, output_w_, output_h_};
    dkCmdBufSetViewports(b.cmdbuf, 0, &vp, 1);
    dkCmdBufSetScissors(b.cmdbuf, 0, &sc, 1);

    DkRasterizerState raster;
    dkRasterizerStateDefaults(&raster);
    raster.cullMode = DkFace_None;
    DkColorWriteState cwrite;
    dkColorWriteStateDefaults(&cwrite);
    dkCmdBufBindRasterizerState(b.cmdbuf, &raster);
    dkCmdBufBindColorWriteState(b.cmdbuf, &cwrite);

    const DkShader* shaders[2] = {&vert_shader_, &frag_shader_};
    dkCmdBufBindShaders(b.cmdbuf, DkStageFlag_Vertex | DkStageFlag_Fragment, shaders, 2);

    const DkGpuAddr data_gpu = dkMemBlockGetGpuAddr(b.data_mem);
    dkCmdBufBindImageDescriptorSet(b.cmdbuf, data_gpu + kDescriptorOffset, kMaxDescriptors);
    dkCmdBufBindSamplerDescriptorSet(b.cmdbuf, data_gpu + kSamplerOffset, 1);

    DkSampler sampler;
    dkSamplerDefaults(&sampler);
    sampler.minFilter = DkFilter_Linear;
    sampler.magFilter = DkFilter_Linear;
    sampler.wrapMode[0] = DkWrapMode_ClampToEdge;
    sampler.wrapMode[1] = DkWrapMode_ClampToEdge;
    auto* data_cpu = static_cast<uint8_t*>(dkMemBlockGetCpuAddr(b.data_mem));
    dkSamplerDescriptorInitialize(reinterpret_cast<DkSamplerDescriptor*>(data_cpu + kSamplerOffset), &sampler);

    recording_ = true;
    return true;
}

bool DekoRenderer::draw_quad(const ShaderParams& params, const DkImage* img0, const DkImage* img1, bool alpha_blend) {
    if (!recording_) return false;
    Batch& b = batches_[batch_idx_];
    if (b.quads >= kMaxQuads) return false;
    if (img0 && b.descriptors + 2u > kMaxDescriptors) return false;

    DkColorState cstate;
    dkColorStateDefaults(&cstate);
    dkColorStateSetBlendEnable(&cstate, 0, alpha_blend);
    dkCmdBufBindColorState(b.cmdbuf, &cstate);

    DkBlendState bstate;
    dkBlendStateDefaults(&bstate);
    dkBlendStateSetFactors(&bstate, DkBlendFactor_One, DkBlendFactor_InvSrcAlpha,
                           DkBlendFactor_One, DkBlendFactor_InvSrcAlpha);
    dkCmdBufBindBlendStates(b.cmdbuf, 0, &bstate, 1);

    auto* cpu = static_cast<uint8_t*>(dkMemBlockGetCpuAddr(b.data_mem));
    std::memcpy(cpu + b.quads * 256u, &params, sizeof(params));
    const DkGpuAddr ubo_addr = dkMemBlockGetGpuAddr(b.data_mem) + b.quads * 256u;
    dkCmdBufBindUniformBuffer(b.cmdbuf, DkStage_Vertex, 0, ubo_addr, 256u);
    dkCmdBufBindUniformBuffer(b.cmdbuf, DkStage_Fragment, 0, ubo_addr, 256u);

    if (img0) {
        const DkImage* imgs[2] = {img0, img1 ? img1 : img0};
        for (uint32_t i = 0; i < 2; ++i) {
            DkImageView view;
            dkImageViewDefaults(&view, imgs[i]);
            auto* desc = reinterpret_cast<DkImageDescriptor*>(
                cpu + kDescriptorOffset + b.descriptors * sizeof(DkImageDescriptor));
            dkImageDescriptorInitialize(desc, &view, false, false);
            dkCmdBufBindTexture(b.cmdbuf, DkStage_Fragment, i, dkMakeTextureHandle(b.descriptors++, 0));
        }
    }

    dkCmdBufBarrier(b.cmdbuf, DkBarrier_None,
                    DkInvalidateFlags_Image | DkInvalidateFlags_Descriptors | DkInvalidateFlags_Shader);
    dkCmdBufDraw(b.cmdbuf, DkPrimitive_Triangles, 6, 1, 0, 0);
    ++b.quads;
    return true;
}

bool DekoRenderer::fill_yuv_params(const AVFrame* f, ShaderParams& p, uint32_t pitch, uint32_t storage_h, int filter_mode) {
    const bool full = (f->color_range == AVCOL_RANGE_JPEG);
    const bool bt709 = (f->colorspace == AVCOL_SPC_BT709) || (f->colorspace == AVCOL_SPC_UNSPECIFIED && f->width >= 1280);
    const float y_scale = full ? 1.0f : (255.0f / 219.0f);
    const float c_scale = full ? 1.0f : (255.0f / 224.0f);
    const float rv = (bt709 ? 1.5748f : 1.402f) * c_scale;
    const float gu = (bt709 ? -0.187324f : -0.344136f) * c_scale;
    const float gv = (bt709 ? -0.468124f : -0.714136f) * c_scale;
    const float bu = (bt709 ? 1.8556f : 1.772f) * c_scale;
    const float y_off = full ? 0.0f : (-16.0f / 255.0f * y_scale);

    p.row0[0] = y_scale; p.row0[1] = 0.0f; p.row0[2] = rv;   p.row0[3] = y_off - rv * (128.0f / 255.0f);
    p.row1[0] = y_scale; p.row1[1] = gu;   p.row1[2] = gv;   p.row1[3] = y_off - (gu + gv) * (128.0f / 255.0f);
    p.row2[0] = y_scale; p.row2[1] = bu;   p.row2[2] = 0.0f; p.row2[3] = y_off - bu * (128.0f / 255.0f);

    p.viewport[0] = static_cast<float>(kLogicalW);
    p.viewport[1] = static_cast<float>(kLogicalH);
    p.viewport[2] = 1.0f / static_cast<float>(pitch);
    p.viewport[3] = 1.0f / static_cast<float>(storage_h);

    p.uvrect[0] = 0.0f;
    p.uvrect[1] = 0.0f;
    p.uvrect[2] = static_cast<float>(f->width) / static_cast<float>(pitch);
    p.uvrect[3] = static_cast<float>(f->height) / static_cast<float>(storage_h);

    p.options[0] = (filter_mode >= 2) ? 5.0f : ((filter_mode == 1) ? 4.0f : 3.0f);
    p.options[1] = 0.0f;
    p.options[2] = 0.0f;
    p.options[3] = 0.0f;
    if (f->chroma_location == AVCHROMA_LOC_UNSPECIFIED || f->chroma_location == AVCHROMA_LOC_LEFT) {
        p.options[2] = 0.5f / static_cast<float>(pitch);
    } else if (f->chroma_location == AVCHROMA_LOC_TOPLEFT) {
        p.options[2] = 0.5f / static_cast<float>(pitch);
        p.options[3] = 0.5f / static_cast<float>(storage_h);
    }
    return true;
}

bool DekoRenderer::draw_video(const DecodedFrameNV12& frame, int filter_mode, bool align_left) {
    if (!recording_ || !frame.hw_frame || frame.width <= 0 || frame.height <= 0) {
        return false;
    }
    const AVFrame* f = frame.hw_frame;
    NvSurfaceDesc surface;
    if (!describe_nvtegra_surface(f, surface)) {
        return false;
    }

    if (import_frames_data_ != nullptr && import_frames_data_ != surface.frames_ref->data) {
        // Hardware frame pool changed (in-band resolution change) — defer cleanup to batch fence
        Batch& cur_b = batches_[batch_idx_];
        for (auto& e : imported_maps_) {
            if (e.mem) cur_b.retired_mem.push_back(e.mem);
            if (e.map_ref) cur_b.retired_bufs.push_back(e.map_ref);
        }
        imported_maps_.clear();
        if (import_frames_ref_) {
            cur_b.retired_bufs.push_back(import_frames_ref_);
            import_frames_ref_ = nullptr;
        }
        import_frames_data_ = nullptr;
    }
    if (!import_frames_ref_) {
        import_frames_ref_ = av_buffer_ref(surface.frames_ref);
        if (!import_frames_ref_) return false;
        import_frames_data_ = surface.frames_ref->data;
    }

    ImportedMap* mapped = nullptr;
    for (auto& e : imported_maps_) {
        if (e.map_data == surface.map_ref->data) {
            if (e.base == surface.base && e.size == surface.size &&
                e.handle == surface.handle && e.pitch == surface.pitch &&
                e.storage_h == surface.storage_h && e.offsets[1] == surface.offsets[1]) {
                mapped = &e;
            }
            break;
        }
    }

    if (!mapped) {
        if (imported_maps_.size() >= 32) {
            return false;
        }
        DkImageLayout layouts[2];
        if (!make_nvtegra_layout(device_, surface, 0, layouts[0]) ||
            !make_nvtegra_layout(device_, surface, 1, layouts[1])) {
            return false;
        }
        AVBufferRef* backing = av_buffer_ref(surface.map_ref);
        if (!backing) return false;
        DkMemBlock block = alloc_mem(
            static_cast<uint32_t>(surface.size),
            DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image,
            surface.base);
        if (!block) {
            av_buffer_unref(&backing);
            return false;
        }
        ImportedMap entry{};
        entry.map_data = surface.map_ref->data;
        entry.base = surface.base;
        entry.size = surface.size;
        entry.handle = surface.handle;
        entry.pitch = surface.pitch;
        entry.storage_h = surface.storage_h;
        entry.offsets[0] = surface.offsets[0];
        entry.offsets[1] = surface.offsets[1];
        entry.map_ref = backing;
        entry.mem = block;
        dkImageInitialize(&entry.planes[0], &layouts[0], block, surface.offsets[0]);
        dkImageInitialize(&entry.planes[1], &layouts[1], block, surface.offsets[1]);
        imported_maps_.push_back(entry);
        mapped = &imported_maps_.back();

        if (!logged_first_import_ && logger_) {
            logged_first_import_ = true;
            logger_->info("DekoRenderer: zero-copy NVTEGRA surface imported (" +
                          std::to_string(f->width) + "x" + std::to_string(f->height) +
                          ", pitch=" + std::to_string(surface.pitch) +
                          ", storageH=" + std::to_string(surface.storage_h) +
                          ", filter=" + std::string(filter_mode >= 2 ? "Lanczos2+Sharp" : (filter_mode == 1 ? "Lanczos2" : "Bilinear")) + ")");
        }
    }

    Batch& b = batches_[batch_idx_];
    auto*& pinned = b.pinned_video[align_left ? 1 : 0];
    if (!pinned) pinned = av_frame_alloc();
    if (!pinned) return false;
    av_frame_unref(pinned);
    if (av_frame_ref(pinned, f) < 0) return false;

    int dst_w = static_cast<int>(kLogicalW);
    int dst_h = (f->height * static_cast<int>(kLogicalW)) / f->width;
    if (dst_h > static_cast<int>(kLogicalH)) {
        dst_h = static_cast<int>(kLogicalH);
        dst_w = (f->width * static_cast<int>(kLogicalH)) / f->height;
    }

    ShaderParams p{};
    p.destination[0] = align_left ? 0.0f : static_cast<float>((static_cast<int>(kLogicalW) - dst_w) / 2);
    p.destination[1] = static_cast<float>((static_cast<int>(kLogicalH) - dst_h) / 2);
    p.destination[2] = static_cast<float>(dst_w);
    p.destination[3] = static_cast<float>(dst_h);
    p.tint[0] = p.tint[1] = p.tint[2] = p.tint[3] = 1.0f;
    fill_yuv_params(f, p, surface.pitch, surface.storage_h, filter_mode);

    dkCmdBufBarrier(b.cmdbuf, DkBarrier_Full, DkInvalidateFlags_L2Cache | DkInvalidateFlags_Image);
    return draw_quad(p, &mapped->planes[0], &mapped->planes[1], false);
}

void DekoRenderer::draw_rect(float x, float y, float w, float h, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (!recording_ || w <= 0.0f || h <= 0.0f) return;
    ShaderParams p{};
    p.destination[0] = x;
    p.destination[1] = y;
    p.destination[2] = w;
    p.destination[3] = h;
    p.uvrect[2] = 1.0f;
    p.uvrect[3] = 1.0f;
    p.tint[0] = r / 255.0f;
    p.tint[1] = g / 255.0f;
    p.tint[2] = b / 255.0f;
    p.tint[3] = a / 255.0f;
    p.viewport[0] = static_cast<float>(kLogicalW);
    p.viewport[1] = static_cast<float>(kLogicalH);
    p.options[0] = 0.0f;
    draw_quad(p, nullptr, nullptr, a < 255);
}

void DekoRenderer::draw_texture(const DekoTexture* tex, float x, float y, float w, float h, uint8_t a) {
    if (!recording_ || !tex || !tex->mem || w <= 0.0f || h <= 0.0f) return;
    const float phys_w = std::max(1.0f, w * (static_cast<float>(output_w_) / static_cast<float>(kLogicalW)));
    const float phys_h = std::max(1.0f, h * (static_cast<float>(output_h_) / static_cast<float>(kLogicalH)));
    const DkImage* img0 = &tex->image;
    const DkImage* img1 = nullptr;
    float lod_frac = 0.0f;
    if (tex->mip_count > 1) {
        const float scale = std::max(static_cast<float>(tex->width) / phys_w,
                                     static_cast<float>(tex->height) / phys_h);
        if (scale > 1.0f) {
            const float max_lod = static_cast<float>(tex->mip_count - 1u);
            const float lod = std::clamp(std::log2(scale), 0.0f, max_lod);
            const uint32_t mip0 = std::min<uint32_t>(static_cast<uint32_t>(lod), tex->mip_count - 1u);
            const uint32_t mip1 = std::min<uint32_t>(mip0 + 1u, tex->mip_count - 1u);
            img0 = &tex->mips[mip0];
            img1 = (mip1 != mip0) ? &tex->mips[mip1] : nullptr;
            lod_frac = (mip1 != mip0) ? (lod - static_cast<float>(mip0)) : 0.0f;
        } else {
            img0 = &tex->mips[0];
        }
    }
    ShaderParams p{};
    p.destination[0] = x;
    p.destination[1] = y;
    p.destination[2] = w;
    p.destination[3] = h;
    p.uvrect[2] = 1.0f;
    p.uvrect[3] = 1.0f;
    p.tint[0] = 1.0f;
    p.tint[1] = 1.0f;
    p.tint[2] = 1.0f;
    p.tint[3] = a / 255.0f;
    p.viewport[0] = static_cast<float>(kLogicalW);
    p.viewport[1] = static_cast<float>(kLogicalH);
    p.options[0] = 1.0f;
    p.options[1] = tex->premultiplied ? 1.0f : 0.0f;
    p.options[2] = lod_frac;
    draw_quad(p, img0, img1, true);
}

uint64_t DekoRenderer::end_frame() {
    if (!recording_) return 0;
    Batch& b = batches_[batch_idx_];
    if (b.timing_mem) {
        dkCmdBufReportCounter(b.cmdbuf, DkCounter_Timestamp, dkMemBlockGetGpuAddr(b.timing_mem) + 16);
    }
    dkCmdBufSignalFence(b.cmdbuf, &b.done, true);
    const auto commands = dkCmdBufFinishList(b.cmdbuf);
    const uint64_t submitted_tick = armGetSystemTick();
    dkQueueSubmitCommands(queue_, commands);
    dkQueuePresentImage(queue_, swapchain_, current_slot_);
    b.submitted = true;
    recording_ = false;
    batch_idx_ = (batch_idx_ + 1u) % kBatches;
    return submitted_tick;
}

DekoTexture* DekoRenderer::create_rgba_texture(const void* rgba, int width, int height, int src_pitch, bool mipmapped) {
    if (!device_ || !rgba || width <= 0 || height <= 0 || width > 4096 || height > 4096 ||
        src_pitch < width * 4) {
        return nullptr;
    }
    if (!mipmapped || (width <= 1 && height <= 1)) {
        auto* tex = new DekoTexture{};
        if (!update_rgba_texture(tex, rgba, width, height, src_pitch)) {
            delete tex;
            return nullptr;
        }
        return tex;
    }

    DkImageLayout layouts[DekoTexture::kMaxMips]{};
    uint32_t offsets[DekoTexture::kMaxMips]{};
    uint32_t strides[DekoTexture::kMaxMips]{};
    int mip_w[DekoTexture::kMaxMips]{};
    int mip_h[DekoTexture::kMaxMips]{};
    uint32_t mip_count = 0;
    uint32_t total_bytes = 0;

    int cur_w = width;
    int cur_h = height;
    while (mip_count < DekoTexture::kMaxMips) {
        const uint32_t stride = align_up(static_cast<uint32_t>(cur_w) * 4u, 64u);
        DkImageLayoutMaker maker;
        dkImageLayoutMakerDefaults(&maker, device_);
        maker.format = DkImageFormat_RGBA8_Unorm;
        maker.dimensions[0] = static_cast<uint32_t>(cur_w);
        maker.dimensions[1] = static_cast<uint32_t>(cur_h);
        maker.flags = DkImageFlags_PitchLinear;
        maker.pitchStride = stride;
        dkImageLayoutInitialize(&layouts[mip_count], &maker);

        const uint32_t lvl_align = std::max<uint32_t>(64u, dkImageLayoutGetAlignment(&layouts[mip_count]));
        total_bytes = align_up(total_bytes, lvl_align);
        offsets[mip_count] = total_bytes;
        strides[mip_count] = stride;
        mip_w[mip_count] = cur_w;
        mip_h[mip_count] = cur_h;
        total_bytes += static_cast<uint32_t>(dkImageLayoutGetSize(&layouts[mip_count]));
        ++mip_count;

        if (cur_w == 1 && cur_h == 1) break;
        cur_w = std::max(1, cur_w / 2);
        cur_h = std::max(1, cur_h / 2);
    }

    const uint32_t needed = align_up(std::max<uint32_t>(total_bytes, 65536u), DK_MEMBLOCK_ALIGNMENT);
    DkMemBlock mem = alloc_mem(needed,
                               DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image);
    if (!mem) return nullptr;

    auto* tex = new DekoTexture{};
    tex->mem = mem;
    tex->capacity = needed;
    tex->width = width;
    tex->height = height;
    tex->mip_count = mip_count;
    tex->premultiplied = true;
    ui_vram_bytes_ += needed;

    auto* gpu_dst = static_cast<uint8_t*>(dkMemBlockGetCpuAddr(mem));
    const auto* src_bytes = static_cast<const uint8_t*>(rgba);

    // Build premultiplied mip pyramid in cached CPU RAM before writing sequentially to CpuUncached memory
    std::vector<uint8_t> prev_buf(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u);
    for (int y = 0; y < height; ++y) {
        const uint8_t* srow = src_bytes + static_cast<size_t>(y) * static_cast<size_t>(src_pitch);
        uint8_t* prow = prev_buf.data() + static_cast<size_t>(y) * static_cast<size_t>(width) * 4u;
        for (int x = 0; x < width; ++x) {
            const uint32_t a = srow[x * 4 + 3];
            prow[x * 4 + 0] = static_cast<uint8_t>((static_cast<uint32_t>(srow[x * 4 + 0]) * a + 127u) / 255u);
            prow[x * 4 + 1] = static_cast<uint8_t>((static_cast<uint32_t>(srow[x * 4 + 1]) * a + 127u) / 255u);
            prow[x * 4 + 2] = static_cast<uint8_t>((static_cast<uint32_t>(srow[x * 4 + 2]) * a + 127u) / 255u);
            prow[x * 4 + 3] = static_cast<uint8_t>(a);
        }
        std::memcpy(gpu_dst + offsets[0] + static_cast<size_t>(y) * strides[0],
                    prow, static_cast<size_t>(width) * 4u);
    }
    dkImageInitialize(&tex->mips[0], &layouts[0], mem, offsets[0]);

    std::vector<uint8_t> next_buf;
    static constexpr uint32_t kTapWeights[4] = {1u, 7u, 7u, 1u};
    for (uint32_t lvl = 1; lvl < mip_count; ++lvl) {
        const int pw = mip_w[lvl - 1];
        const int ph = mip_h[lvl - 1];
        const int nw = mip_w[lvl];
        const int nh = mip_h[lvl];
        next_buf.resize(static_cast<size_t>(nw) * static_cast<size_t>(nh) * 4u);

        for (int oy = 0; oy < nh; ++oy) {
            const int ys[4] = {
                std::clamp(2 * oy - 1, 0, ph - 1),
                std::clamp(2 * oy,     0, ph - 1),
                std::clamp(2 * oy + 1, 0, ph - 1),
                std::clamp(2 * oy + 2, 0, ph - 1),
            };
            uint8_t* drow = next_buf.data() + static_cast<size_t>(oy) * static_cast<size_t>(nw) * 4u;
            for (int ox = 0; ox < nw; ++ox) {
                const int xs[4] = {
                    std::clamp(2 * ox - 1, 0, pw - 1),
                    std::clamp(2 * ox,     0, pw - 1),
                    std::clamp(2 * ox + 1, 0, pw - 1),
                    std::clamp(2 * ox + 2, 0, pw - 1),
                };
                uint32_t acc[4]{0, 0, 0, 0};
                for (int ky = 0; ky < 4; ++ky) {
                    const uint32_t wy = kTapWeights[ky];
                    const uint8_t* srow = prev_buf.data() + static_cast<size_t>(ys[ky]) * static_cast<size_t>(pw) * 4u;
                    for (int kx = 0; kx < 4; ++kx) {
                        const uint32_t wxy = wy * kTapWeights[kx];
                        const uint8_t* sp = srow + static_cast<size_t>(xs[kx]) * 4u;
                        acc[0] += sp[0] * wxy;
                        acc[1] += sp[1] * wxy;
                        acc[2] += sp[2] * wxy;
                        acc[3] += sp[3] * wxy;
                    }
                }
                const uint8_t out_a = static_cast<uint8_t>((acc[3] + 128u) >> 8);
                drow[ox * 4 + 0] = std::min<uint8_t>(out_a, static_cast<uint8_t>((acc[0] + 128u) >> 8));
                drow[ox * 4 + 1] = std::min<uint8_t>(out_a, static_cast<uint8_t>((acc[1] + 128u) >> 8));
                drow[ox * 4 + 2] = std::min<uint8_t>(out_a, static_cast<uint8_t>((acc[2] + 128u) >> 8));
                drow[ox * 4 + 3] = out_a;
            }
            std::memcpy(gpu_dst + offsets[lvl] + static_cast<size_t>(oy) * strides[lvl],
                        drow, static_cast<size_t>(nw) * 4u);
        }
        dkImageInitialize(&tex->mips[lvl], &layouts[lvl], mem, offsets[lvl]);
        prev_buf.swap(next_buf);
    }

    tex->image = tex->mips[0];
    return tex;
}

bool DekoRenderer::update_rgba_texture(DekoTexture* tex, const void* rgba, int width, int height, int src_pitch) {
    if (!device_ || !tex || !rgba || width <= 0 || height <= 0 || width > 4096 || height > 4096 ||
        src_pitch < width * 4) {
        return false;
    }
    const uint32_t stride = align_up(static_cast<uint32_t>(width) * 4u, 64u);
    DkImageLayoutMaker maker;
    dkImageLayoutMakerDefaults(&maker, device_);
    maker.format = DkImageFormat_RGBA8_Unorm;
    maker.dimensions[0] = static_cast<uint32_t>(width);
    maker.dimensions[1] = static_cast<uint32_t>(height);
    maker.flags = DkImageFlags_PitchLinear;
    maker.pitchStride = stride;
    DkImageLayout layout;
    dkImageLayoutInitialize(&layout, &maker);
    // Pre-size blocks to at least 64 KiB so dynamic overlay lines reuse existing DkMemBlocks without nvMapCreate/nvMapClose
    const uint32_t needed = align_up(std::max<uint32_t>(dkImageLayoutGetSize(&layout), 65536u), DK_MEMBLOCK_ALIGNMENT);

    if (!tex->mem || tex->capacity < needed) {
        DkMemBlock mem = alloc_mem(needed,
                                   DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image);
        if (!mem) return false;
        retire_texture_memory(tex->mem);
        if (tex->capacity > 0 && ui_vram_bytes_ >= tex->capacity) {
            ui_vram_bytes_ -= tex->capacity;
        }
        ui_vram_bytes_ += needed;
        tex->mem = mem;
        tex->capacity = needed;
    }

    auto* dst = static_cast<uint8_t*>(dkMemBlockGetCpuAddr(tex->mem));
    const auto* src = static_cast<const uint8_t*>(rgba);
    std::vector<uint8_t> row_buf(static_cast<size_t>(width) * 4u);
    for (int row = 0; row < height; ++row) {
        const uint8_t* srow = src + static_cast<size_t>(row) * static_cast<size_t>(src_pitch);
        for (int x = 0; x < width; ++x) {
            const uint32_t a = srow[x * 4 + 3];
            row_buf[x * 4 + 0] = static_cast<uint8_t>((static_cast<uint32_t>(srow[x * 4 + 0]) * a + 127u) / 255u);
            row_buf[x * 4 + 1] = static_cast<uint8_t>((static_cast<uint32_t>(srow[x * 4 + 1]) * a + 127u) / 255u);
            row_buf[x * 4 + 2] = static_cast<uint8_t>((static_cast<uint32_t>(srow[x * 4 + 2]) * a + 127u) / 255u);
            row_buf[x * 4 + 3] = static_cast<uint8_t>(a);
        }
        std::memcpy(dst + static_cast<size_t>(row) * stride, row_buf.data(), row_buf.size());
    }

    tex->width = width;
    tex->height = height;
    tex->mip_count = 1;
    tex->premultiplied = true;
    dkImageInitialize(&tex->image, &layout, tex->mem, 0);
    tex->mips[0] = tex->image;
    return true;
}

uint32_t DekoRenderer::vram_used_mb() const {
    uint64_t total = static_vram_bytes_ + ui_vram_bytes_;
    for (const auto& e : imported_maps_) {
        total += e.size;
    }
    return static_cast<uint32_t>((total + (512u * 1024u)) / (1024u * 1024u));
}

void DekoRenderer::retire_texture_memory(DkMemBlock mem) {
    if (!mem) return;
    // Between frames batch_idx_ already points to the next frame. Its fence
    // can complete before the last submitted draw that sampled this texture.
    const auto last = recording_ ? batch_idx_ : (batch_idx_ + kBatches - 1u) % kBatches;
    if (queue_ && (recording_ || batches_[last].submitted))
        batches_[last].retired_mem.push_back(mem);
    else
        dkMemBlockDestroy(mem);
}

void DekoRenderer::destroy_texture(DekoTexture* tex) {
    if (!tex) return;
    if (tex->capacity > 0 && ui_vram_bytes_ >= tex->capacity) {
        ui_vram_bytes_ -= tex->capacity;
    }
    retire_texture_memory(tex->mem);
    delete tex;
}

} // namespace switchlink
