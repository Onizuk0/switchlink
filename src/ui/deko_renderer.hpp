#pragma once

#include "core/logger.hpp"
#include "video/video_decoder.hpp"

#include <deko3d.h>

#include <cstdint>
#include <vector>

struct AVBufferRef;
struct AVFrame;

namespace switchlink {

struct DekoTexture {
    static constexpr uint32_t kMaxMips = 6;
    DkMemBlock mem = nullptr;
    DkImage image{};
    DkImage mips[kMaxMips]{};
    uint32_t mip_count = 0;
    int width = 0;
    int height = 0;
    uint32_t capacity = 0;
    bool premultiplied = false;
};

class DekoRenderer {
public:
    DekoRenderer() = default;
    ~DekoRenderer();

    DekoRenderer(const DekoRenderer&) = delete;
    DekoRenderer& operator=(const DekoRenderer&) = delete;

    bool init(Logger& logger);
    void shutdown();

    void clear_video_cache();

    bool begin_frame(uint8_t bg_r, uint8_t bg_g, uint8_t bg_b);
    bool draw_video(const DecodedFrameNV12& frame, int filter_mode, bool align_left = false);
    void draw_rect(float x, float y, float w, float h, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
    void draw_texture(const DekoTexture* tex, float x, float y, float w, float h, uint8_t a = 255);
    uint64_t end_frame();

    DekoTexture* create_rgba_texture(const void* rgba, int width, int height, int src_pitch, bool mipmapped = true);
    bool update_rgba_texture(DekoTexture* tex, const void* rgba, int width, int height, int src_pitch);
    void destroy_texture(DekoTexture* tex);

    uint32_t output_width() const { return output_w_; }
    uint32_t output_height() const { return output_h_; }
    double last_gpu_ms() const { return last_gpu_ms_; }
    double last_vsync_wait_ms() const { return last_vsync_wait_ms_; }
    uint32_t vram_used_mb() const;

private:
    static constexpr uint32_t kBatches = 2;
    static constexpr uint32_t kMaxQuads = 2048;
    static constexpr uint32_t kMaxDescriptors = 256;
    static constexpr uint32_t kCommandBytes = 262144;
    static constexpr uint32_t kDescriptorOffset = kMaxQuads * 256; // 65536
    static constexpr uint32_t kSamplerOffset = kDescriptorOffset + kMaxDescriptors * sizeof(DkImageDescriptor); // 69632
    static constexpr uint32_t kDataBytes = 540672;

    struct ShaderParams {
        float destination[4];
        float uvrect[4];
        float tint[4];
        float viewport[4];
        float row0[4];
        float row1[4];
        float row2[4];
        float options[4];
    };
    static_assert(sizeof(ShaderParams) == 128, "ShaderParams must be 128 bytes");

    struct Batch {
        DkMemBlock cmd_mem = nullptr;
        DkMemBlock data_mem = nullptr;
        DkMemBlock timing_mem = nullptr;
        DkCmdBuf cmdbuf = nullptr;
        DkFence available{};
        DkFence done{};
        bool submitted = false;
        uint32_t quads = 0;
        uint32_t descriptors = 0;
        AVFrame* pinned_video[2]{};
        std::vector<DkMemBlock> retired_mem;
        std::vector<AVBufferRef*> retired_bufs;
    };

    struct ImportedMap {
        void* map_data = nullptr;
        void* base = nullptr;
        size_t size = 0;
        uint32_t handle = 0;
        uint32_t pitch = 0;
        uint32_t storage_h = 0;
        size_t offsets[2]{};
        AVBufferRef* map_ref = nullptr;
        DkMemBlock mem = nullptr;
        DkImage planes[2]{};
    };

    DkMemBlock alloc_mem(uint32_t bytes, uint32_t flags, void* storage = nullptr);
    void retire_texture_memory(DkMemBlock mem);
    bool load_shader(DkShader& out, const unsigned char* code, size_t size, uint32_t offset);
    void release_import_group_idle();
    bool draw_quad(const ShaderParams& params, const DkImage* img0, const DkImage* img1, bool alpha_blend);
    bool fill_yuv_params(const AVFrame* f, ShaderParams& p, uint32_t pitch, uint32_t storage_h, int filter_mode);

    Logger* logger_ = nullptr;
    DkDevice device_ = nullptr;
    DkQueue queue_ = nullptr;
    DkSwapchain swapchain_ = nullptr;
    DkMemBlock fb_mem_ = nullptr;
    DkImage outputs_[2]{};
    DkMemBlock code_mem_ = nullptr;
    DkShader vert_shader_{};
    DkShader frag_shader_{};

    Batch batches_[kBatches]{};
    uint32_t batch_idx_ = 0;
    int current_slot_ = 0;
    bool recording_ = false;
    uint32_t output_w_ = 1280;
    uint32_t output_h_ = 720;

    AVBufferRef* import_frames_ref_ = nullptr;
    void* import_frames_data_ = nullptr;
    std::vector<ImportedMap> imported_maps_;
    bool logged_first_import_ = false;
    uint64_t static_vram_bytes_ = 0;
    uint64_t ui_vram_bytes_ = 0;
    double last_gpu_ms_ = 0.0;
    double last_vsync_wait_ms_ = 0.0;
};

} // namespace switchlink
