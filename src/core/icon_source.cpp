#include "core/game_icon.hpp"
#include "core/shortcut_options.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <png.h>

namespace switchlink::game_icon {
namespace {
// Area resampling with coverage weights. RGB from fully transparent pixels
// must affect neither the palette nor the edges of the scaled artwork.
DecodedCoverRGBA reduce(const DecodedCoverRGBA& src, int limit) {
    const int w = src.width, h = src.height, side = std::max(w, h);
    if (side <= limit) return src;
    const int dw = std::max(1, (w * limit + side / 2) / side);
    const int dh = std::max(1, (h * limit + side / 2) / side);
    DecodedCoverRGBA result{dw, dh, std::vector<uint8_t>(dw * dh * 4)};
    for (int y = 0; y < dh; ++y) for (int x = 0; x < dw; ++x) {
        const int x0 = x*w, y0 = y*h, x1 = x0+w, y1 = y0+h;
        uint64_t rgb[3]{}, alpha = 0;
        for (int sy = y0/dh; sy*dh < y1; ++sy) {
            const int wy = std::min(y1, (sy+1)*dh) - std::max(y0, sy*dh);
            for (int sx = x0/dw; sx*dw < x1; ++sx) {
                const int wx = std::min(x1, (sx+1)*dw) - std::max(x0, sx*dw);
                const auto* p = src.pixels.data() + (sy*w+sx)*4;
                const uint64_t a = wx * wy * p[3];
                alpha += a;
                for (int k=0; k<3; ++k) rgb[k] += a*p[k];
            }
        }
        auto* dst = result.pixels.data() + (y*dw+x)*4;
        if (alpha) for (int k=0; k<3; ++k) dst[k] = (rgb[k]+alpha/2)/alpha;
        dst[3] = (alpha + w*h/2)/(w*h);
    }
    return result;
}

struct Hsl { double h, s, l; };
Hsl to_hsl(double r, double g, double b) {
    const double hi = std::max({r,g,b}), lo = std::min({r,g,b});
    const double d = hi - lo, l = (hi + lo) / 510.;
    if (d == 0) return {0, 0, l};
    double h = hi == r ? (g-b)/d : hi == g ? 2+(b-r)/d : 4+(r-g)/d;
    if (h < 0) h += 6;
    return {h/6, d/(255*(1-std::abs(2*l-1))), l};
}
} // namespace

Palette analyze(const DecodedCoverRGBA& image) {
    if (image.width <= 0 || image.height <= 0 || image.width > 4096 || image.height > 4096 ||
        image.pixels.size() != size_t(image.width*image.height*4)) return {};
    const auto small = reduce(image, 200);
    struct Bucket {
        int r = 0, g = 0, b = 0, count = 0, edge = 0;
        double h = 0, s = 0, l = 0;
        IconBackground rgb() const {
            auto mean = [this](int sum) { return (sum + count/2) / count; };
            return IconBackground((mean(r)<<16) | (mean(g)<<8) | mean(b));
        }
    };
    std::array<Bucket, 18*4*4> buckets{};
    const int w = small.width, h = small.height;
    const int inset = std::max(1, std::max(w,h)/50);
    auto visible = [&](int x, int y) {
        return x >= 0 && y >= 0 && x < w && y < h && small.pixels[(y*w+x)*4+3] >= 128;
    };
    int total = 0, edges = 0;
    double light = 0;
    for (int y=0; y<h; ++y) for (int x=0; x<w; ++x) {
        if (!visible(x,y)) continue;
        const auto* p = small.pixels.data() + (y*w+x)*4;
        const auto hsl = to_hsl(p[0],p[1],p[2]);
        auto& bin = buckets[(int(hsl.h*18)%18)*16 + std::min(3,int(hsl.s*4))*4 + std::min(3,int(hsl.l*4))];
        ++bin.count;
        bin.r += p[0]; bin.g += p[1]; bin.b += p[2];
        bin.h += hsl.h; bin.s += hsl.s; bin.l += hsl.l;
        if (!visible(x-inset,y) || !visible(x+inset,y) || !visible(x,y-inset) || !visible(x,y+inset)) {
            ++bin.edge;
            ++edges;
        }
        ++total;
        light += hsl.l;
    }

    Palette result;
    if (!total) return result;
    result.colors[0] = light > total*.55 ? IconBackground::Original : IconBackground::White;
    std::array<Bucket*, 18*4*4> ranked{};
    int count = 0;
    Bucket* best = nullptr;
    double top = 0;
    for (auto& c : buckets) {
        if (!c.count) continue;
        c.h /= c.count; c.s /= c.count; c.l /= c.count;
        const double ratio = double(c.count)/total;
        if (ratio >= .005) ranked[count++] = &c;
        if (c.s < .12 || c.l < .06 || c.l > .96 || ratio < .002) continue;
        const double lightness = 1 - .7*std::pow(std::abs(2*c.l-1), 1.5);
        double score = std::pow(c.s, 1.5) * lightness * std::sqrt(ratio);
        // A large pastel highlight inside a character is rarely a good surround.
        // Preserve pastels that already run along the silhouette of the icon.
        const double contact = std::min(1., c.edge / (edges * ratio));
        score *= 1 - .55 * std::clamp((c.l-.70)/.15, 0., 1.) * (1-contact);
        if (score > top) { top = score; best = &c; }
    }
    if (best) result.colors[0] = best->rgb();
    std::stable_sort(ranked.begin(), ranked.begin()+count, [](const auto* a, const auto* b) {
        return a->count > b->count;
    });
    std::array<Bucket*, Palette::capacity> chosen{best};
    for (int i=0; i<count && result.count<Palette::capacity; ++i) {
        const auto* candidate = ranked[i];
        bool similar = candidate->rgb() == result.colors[0];
        for (int j=0; !similar && j<result.count; ++j) {
            const auto* other = chosen[j];
            if (!other) continue;
            const double dh = std::abs(candidate->h-other->h);
            similar = (std::min(dh,1-dh) < 30./360 || (candidate->s < .12 && other->s < .12)) &&
                std::abs(candidate->s-other->s) < .2 && std::abs(candidate->l-other->l) < .2;
        }
        if (similar) continue;
        chosen[result.count] = ranked[i];
        result.colors[result.count++] = candidate->rgb();
    }
    return result;
}

Source load_file(const std::string& path) {
    if (!shortcut::image_path(path)) return {};
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    const auto len = in.tellg();
    if (len < 8 || len > 16*1024*1024) return {};
    std::vector<uint8_t> bytes(static_cast<size_t>(len));
    if (!in.seekg(0) || !in.read(reinterpret_cast<char*>(bytes.data()), len)) return {};
    DecodedCoverRGBA src;
    if (!png_sig_cmp(bytes.data(), 0, 8)) {
        png_image png{};
        png.version = PNG_IMAGE_VERSION;
        if (png_image_begin_read_from_memory(&png, bytes.data(), bytes.size()) &&
            png.width <= 4096 && png.height <= 4096) {
            png.format = PNG_FORMAT_RGBA;
            src.width = int(png.width);
            src.height = int(png.height);
            src.pixels.resize(PNG_IMAGE_SIZE(png));
            if (!png_image_finish_read(&png, nullptr, src.pixels.data(), 0, nullptr)) src = {};
        }
        png_image_free(&png);
    } else if (bytes[0] == 0xff && bytes[1] == 0xd8) {
        if (!CoverLoader::decode_jpeg(bytes, src, false, true)) return {};
    } else {
        src = decode(bytes);
    }
    if (!src.width || !src.height) return {};
    const int width = src.width, height = src.height;
    if (std::max(width,height) > 512) src = reduce(src, 512);
    const int side = std::max({32, src.width, src.height});
    if (src.width != side || src.height != side) {
        DecodedCoverRGBA square{side, side, std::vector<uint8_t>(side*side*4)};
        for (int y=0; y<src.height; ++y) {
            const int offset = ((y+(side-src.height)/2)*side + (side-src.width)/2)*4;
            std::copy_n(src.pixels.data()+y*src.width*4, src.width*4, square.pixels.data()+offset);
        }
        src = std::move(square);
    }
    for (size_t i=3; i<src.pixels.size(); i+=4)
        if (src.pixels[i]) return {std::move(src), "file", width, height};
    return {};
}
} // namespace switchlink::game_icon
