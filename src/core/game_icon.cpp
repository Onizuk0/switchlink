#include "core/game_icon.hpp"
#include "core/platform.hpp"
#include <filesystem>
#include <fstream>
#include <zlib.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <csetjmp>
#include <cstring>
#include <jpeglib.h>
#include <png.h>

namespace switchlink::game_icon {
namespace {
using Bytes = std::span<const uint8_t>;
using Buffer = std::vector<uint8_t>;

uint32_t le(const uint8_t* p, int n = 4) {
    uint32_t v = 0;
    for (int i = n - 1; i >= 0; --i) v = (v << 8) | p[i];
    return v;
}

DecodedCoverRGBA decode_entry(Bytes src) {
    DecodedCoverRGBA out;
    if (src.size() < 8) return {};
    if (src[0] == 0xff && src[1] == 0xd8)
        return CoverLoader::decode_jpeg(src, out, true) ? std::move(out) : DecodedCoverRGBA{};
    if (png_sig_cmp(src.data(), 0, 8) == 0) {
        png_image png{};
        png.version = PNG_IMAGE_VERSION;
        if (png_image_begin_read_from_memory(&png, src.data(), src.size()) &&
            png.width == png.height && png.width >= 32 && png.width <= 512) {
            png.format = PNG_FORMAT_RGBA;
            out.width = out.height = static_cast<int>(png.width);
            out.pixels.resize(PNG_IMAGE_SIZE(png));
            if (!png_image_finish_read(&png, nullptr, out.pixels.data(), 0, nullptr)) out = {};
        }
        png_image_free(&png);
        return out;
    }
    // ICO DIBs are bottom-up and store the XOR bitmap and 1-bit AND mask together.
    if (src.size() < 40 || le(src.data()) != 40 || le(src.data() + 16) != 0) return {};
    const auto* h = src.data();
    const unsigned size = le(h + 4);
    const unsigned bits = le(h + 14, 2);
    if (size < 32 || size > 512 || le(h + 8) != size * 2 ||
        (bits != 32 && bits != 24 && bits != 8 && bits != 4 && bits != 1)) return {};
    const auto colors = bits <= 8 ? (le(h + 32) ? le(h + 32) : (1u << bits)) : 0;
    if (colors > 256) return {};
    const size_t start = 40 + 4 * colors;
    const size_t stride = ((size * bits + 31) / 32) * 4, mask_stride = ((size + 31) / 32) * 4;
    const size_t mask = start + size * stride;
    if (mask > src.size()) return {};
    const bool has_mask = mask + size * mask_stride <= src.size();
    out.width = out.height = size;
    out.pixels.resize(size * size * 4);
    bool alpha = false;
    for (unsigned y = 0; y < size; ++y) {
        auto* row = h + start + stride * (size - y - 1);
        for (unsigned x = 0; x < size; ++x) {
            auto* dst = out.pixels.data() + 4 * (y * size + x);
            const auto* pixel = row + (x * bits) / 8;
            if (bits <= 8) {
                const unsigned index = (*pixel >> (8 - bits - (x * bits % 8))) & ((1u << bits) - 1);
                if (index >= colors) return {};
                pixel = h + 40 + 4 * index;
            }
            dst[0] = pixel[2]; dst[1] = pixel[1]; dst[2] = pixel[0];
            dst[3] = bits == 32 ? pixel[3] : 0;
            alpha |= dst[3] != 0;
        }
    }
    if (!alpha) {
        for (unsigned y = 0; y < size; ++y) for (unsigned x = 0; x < size; ++x) {
            const auto offset = mask + mask_stride * (size - y - 1) + x / 8;
            out.pixels[(y * size + x) * 4 + 3] = has_mask && (h[offset] & (128 >> (x % 8))) ? 0 : 255;
        }
    }
    return out;
}

struct Error { jpeg_error_mgr manager; jmp_buf jump; };
struct Encoder {
    jpeg_compress_struct state{};
    Error error{};
    unsigned char* out = nullptr;
    unsigned long len = 0;
    ~Encoder() { jpeg_destroy_compress(&state); std::free(out); }
};

Buffer home_jpeg(Buffer& pixels) {
    Encoder e;
    auto& c = e.state;
    c.err = jpeg_std_error(&e.error.manager);
    e.error.manager.error_exit = [](j_common_ptr p) { longjmp(reinterpret_cast<Error*>(p->err)->jump, 1); };
    if (setjmp(e.error.jump)) return {};
    jpeg_create_compress(&c);
    jpeg_mem_dest(&c, &e.out, &e.len);
    c.image_width = c.image_height = 256;
    c.input_components = 3;
    c.in_color_space = JCS_RGB;
    jpeg_set_defaults(&c);
    jpeg_set_quality(&c, 94, TRUE);
    jpeg_start_compress(&c, TRUE);
    while (c.next_scanline < c.image_height) {
        JSAMPROW row = pixels.data() + c.next_scanline * 256 * 3;
        jpeg_write_scanlines(&c, &row, 1);
    }
    jpeg_finish_compress(&c);
    return {e.out, e.out + e.len};
}

void overlay_badge(Buffer& canvas, Bytes badge) {
    // Low-pass the badge in premultiplied space before the final 2:1 reduction.
    // This smooths both the alpha contour and the black/white lines without dark halos.
    constexpr int weights[] = {1, 4, 6, 4, 1};
    for (int y = 0; y < 64; ++y) for (int x = 0; x < 64; ++x) {
        int alpha = 0, premul[3]{};
        for (int j = -2; j <= 2; ++j) for (int i = -2; i <= 2; ++i) {
            if (x+i < 0 || x+i >= 64 || y+j < 0 || y+j >= 64) continue;
            const auto* p = badge.data() + 4 * ((y+j)*64 + x+i);
            const int weight = weights[i+2] * weights[j+2] * p[3];
            alpha += weight;
            for (int k = 0; k < 3; ++k) premul[k] += weight * p[k];
        }
        auto* dst = canvas.data() + 3 * ((y + 436) * 512 + x + 436);
        constexpr int full = 256 * 255;
        for (int k = 0; k < 3; ++k)
            dst[k] = (premul[k] + (full - alpha) * dst[k] + full / 2) / full;
    }
}

bool valid_hash(std::string_view value) {
    return value.size() == 40 && value.find_first_not_of("0123456789abcdefABCDEF") == value.npos;
}
} // namespace

std::string asset_hash(std::string_view json, std::string_view key) {
    const auto field = "\"" + std::string(key) + "\"";
    auto pos = json.find(field);
    if (pos == json.npos) return {};
    pos = json.find_first_not_of(" \r\n\t", pos + field.size());
    if (pos == json.npos || json[pos] != ':') return {};
    pos = json.find_first_not_of(" \r\n\t", pos + 1);
    if (pos == json.npos || json[pos] != '"' || json.size() - pos < 42 || json[pos + 41] != '"') return {};
    const auto hash = json.substr(pos + 1, 40);
    return valid_hash(hash) ? std::string(hash) : std::string{};
}

DecodedCoverRGBA decode(Bytes bytes) {
    if (bytes.size() < 6 || le(bytes.data()) != 0x10000) return decode_entry(bytes);
    const auto count = le(bytes.data() + 4, 2);
    if (count > 64 || 6 + count * 16 > bytes.size()) return {};
    DecodedCoverRGBA best;
    for (unsigned i = 0; i < count; ++i) {
        const auto* entry = bytes.data() + 6 + i * 16;
        const size_t len = le(entry + 8), offset = le(entry + 12);
        if (offset > bytes.size() || len > bytes.size() - offset) continue;
        auto image = decode_entry(bytes.subspan(offset, len));
        if (image.width > best.width) best = std::move(image);
        if (best.width == 512) break;
    }
    return best;
}

Buffer compose(const DecodedCoverRGBA& image, Bytes badge, IconBackground background) {
    const int n = image.width;
    if (n < 32 || n > 512 || image.height != n || image.pixels.size() != size_t(n * n * 4) ||
        (!badge.empty() && badge.size() != 64 * 64 * 4)) return {};
    // Flatten transparency before interpolation to avoid fringes on the HOME JPEG.
    const auto bg = icon_background_rgb(background == IconBackground::Accent ? accent(image) : background);
    auto blend = [](int src, int dest, int alpha) { return (src * alpha + dest * (255 - alpha) + 127) / 255; };
    Buffer rgb(n * n * 3);
    for (int i = 0; i < n * n; ++i) for (int k = 0; k < 3; ++k)
        rgb[3*i+k] = blend(image.pixels[4*i+k], bg[k], image.pixels[4*i+3]);
    Buffer canvas(512 * 512 * 3);
    for (int y = 0; y < 512; ++y) {
        const float fy = std::max(0.f, (y + .5f) * n / 512.f - .5f);
        const int y0 = int(fy), y1 = std::min(n - 1, y0 + 1);
        for (int x = 0; x < 512; ++x) {
            const float fx = std::max(0.f, (x + .5f) * n / 512.f - .5f);
            const int x0 = int(fx), x1 = std::min(n - 1, x0 + 1);
            for (int k = 0; k < 3; ++k) {
                auto sample = [&](int row) {
                    const auto* p = rgb.data() + 3 * row * n + k;
                    return std::lerp(float(p[x0*3]), float(p[x1*3]), fx - x0);
                };
                canvas[(y * 512 + x)*3 + k] = uint8_t(std::lerp(sample(y0), sample(y1), fy - y0) + .5f);
            }
        }
    }
    if (!badge.empty()) overlay_badge(canvas, badge);
    // HOME consumes a baseline 256px JPEG. Area-sample the 512px master.
    Buffer home(256 * 256 * 3);
    for (int y = 0; y < 256; ++y) for (int x = 0; x < 256; ++x) for (int k = 0; k < 3; ++k) {
        auto* p = canvas.data() + (y * 512 + x) * 6 + k;
        home[(y * 256 + x)*3+k] = (p[0] + p[3] + p[1536] + p[1539] + 2) / 4;
    }
    return home_jpeg(home);
}

DecodedCoverRGBA decode_stream(uint32_t side, Bytes bytes) {
    if (side < 32 || side > 512 || bytes.empty() || bytes.size() > 1024 * 1024) return {};
    auto image = decode(bytes);
    if (image.width == int(side)) return image;
    const size_t size = side * side * 4u;
    Buffer raw(size);
    if (bytes.size() == size) {
        std::memcpy(raw.data(), bytes.data(), size);
    } else {
        uLongf len = size;
        if (uncompress(raw.data(), &len, bytes.data(), bytes.size()) != Z_OK || len != size) return {};
    }
    bool visible = false;
    for (size_t i = 3; i < size; i += 4) visible |= raw[i] != 0;
    if (!visible) return {};
    return {int(side), int(side), std::move(raw)};
}

static std::filesystem::path stream_path(uint64_t host, uint64_t game) {
    return std::filesystem::path(Platform::data_dir()) / "icons" /
           (std::to_string(host) + "_" + std::to_string(game) + ".rgba");
}

bool has_better_stream_icon(const GameShortcut& entry) {
    const auto& game = entry.game;
    std::error_code ec;
    const auto size = std::filesystem::file_size(stream_path(game.host_client_id, game.game_id), ec);
    return !ec && size > sizeof(uint32_t) + 4u * entry.icon_size * entry.icon_size;
}

static DecodedCoverRGBA read_stream(uint64_t host, uint64_t game) {
    const auto path = stream_path(host, game);
    std::ifstream in(path, std::ios::binary);
    if (!in) in.open(path.string() + ".old", std::ios::binary);
    uint32_t side = 0;
    if (!in.read(reinterpret_cast<char*>(&side), sizeof(side)) || side < 32 || side > 512) return {};
    DecodedCoverRGBA image{int(side), int(side), Buffer(side * side * 4)};
    if (!in.read(reinterpret_cast<char*>(image.pixels.data()), image.pixels.size())) return {};
    return image;
}

bool store_stream(const StreamIcon& icon) {
    if (!icon.host || !icon.game || read_stream(icon.host, icon.game).width >= int(icon.side)) return false;
    const auto image = decode_stream(icon.side, icon.bytes);
    if (!image.width) return false;
    const auto path = stream_path(icon.host, icon.game);
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    const auto temp = path.string() + ".tmp";
    std::ofstream out(temp, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(&icon.side), sizeof(icon.side));
    out.write(reinterpret_cast<const char*>(image.pixels.data()), image.pixels.size());
    out.close();
    if (out) {
        std::filesystem::rename(temp, path, ec);
        if (!ec) return true;
        // SD filesystems can reject replacing a file with rename. Keep the last
        // good image readable even if the second move is interrupted.
        const auto old = path.string() + ".old";
        if (std::filesystem::exists(path, ec)) {
            std::filesystem::remove(old, ec);
            std::filesystem::rename(path, old, ec);
            if (!ec) {
                std::filesystem::rename(temp, path, ec);
                if (!ec) {
                    std::filesystem::remove(old, ec);
                    return true;
                }
                std::filesystem::rename(old, path, ec);
            }
        }
    }
    std::filesystem::remove(temp, ec);
    return false;
}

static DecodedCoverRGBA fetch_steam(uint64_t game, int current_size, const std::atomic<bool>& cancel) {
    if (!game || game > 0xffffff || current_size >= 512) return {};
    const std::string id = std::to_string(game);
    Buffer data;
    std::string client, small;
    if (CoverLoader::download("https://api.steamcmd.net/v1/info/" + id, data, cancel)) {
        const std::string_view json(reinterpret_cast<const char*>(data.data()), data.size());
        client = asset_hash(json, "clienticon");
        small = asset_hash(json, "icon");
    }
    DecodedCoverRGBA best;
    const std::string base = "https://shared.fastly.steamstatic.com/community_assets/images/apps/" + id + "/";
    auto try_asset = [&](const std::string& hash, const char* ext) {
        if (valid_hash(hash) && CoverLoader::download(base + hash + ext, data, cancel)) {
            auto candidate = decode(data);
            if (candidate.width > best.width) best = std::move(candidate);
        }
    };
    try_asset(client, ".ico");
    if (std::max(current_size, best.width) < 256) {
        // The community hub also exposes the small JPEG when the metadata API is down.
        if (small.empty() && CoverLoader::download("https://steamcommunity.com/app/" + id, data, cancel)) {
            const std::string_view html(reinterpret_cast<const char*>(data.data()), data.size());
            const auto path = "/images/apps/" + id + "/";
            const auto pos = html.find(path);
            if (pos != html.npos) small = html.substr(pos + path.size(), 40);
        }
        try_asset(small, ".jpg");
    }
    return best;
}

Source best_source(const RecentGame& target, const std::atomic<bool>& cancel, int current_size) {
    auto best = read_stream(target.host_client_id, target.game_id);
    const char* origin = "stream";
    auto remote = fetch_steam(target.game_id, std::max(current_size, best.width), cancel);
    auto transparent = [](const DecodedCoverRGBA& image) {
        for (size_t i = 3; i < image.pixels.size(); i += 4)
            if (image.pixels[i] < 128) return true;
        return false;
    };
    if (remote.width > best.width ||
        (remote.width == best.width && transparent(remote) && !transparent(best))) {
        best = std::move(remote);
        origin = "steam";
    }
    if (cancel || !best.width) return {};
    const int size = best.width;
    return {std::move(best), origin, size, size};
}

Art render(const Source& source, Bytes badge, IconBackground background) {
    const auto& image = source.image;
    const auto color = background == IconBackground::Accent ? accent(image) : background;
    auto jpeg = compose(image, badge, color);
    if (jpeg.empty() || jpeg.size() > 0x20000) return {};
    Art art{image.width, std::move(jpeg), source.origin};
    art.color = color;
    for (size_t i = 3; i < image.pixels.size(); i += 4) {
        art.transparent_pixels += image.pixels[i] == 0;
        art.partial_alpha_pixels += image.pixels[i] > 0 && image.pixels[i] < 255;
    }
    return art;
}

Art fetch(const RecentGame& target, int current_size, Bytes badge, const std::atomic<bool>& cancel,
          IconBackground background, bool repaint) {
    auto best = best_source(target, cancel, repaint ? 0 : current_size);
    if (!best.image.width || best.image.width < current_size ||
        (!repaint && best.image.width == current_size)) return {};
    return render(best, badge, background);
}
} // namespace switchlink::game_icon
