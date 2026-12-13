#include "core/cover_loader.hpp"
#include "core/platform.hpp"

#include <algorithm>
#include <csetjmp>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <vector>

#include <curl/curl.h>
#include <jpeglib.h>

namespace switchlink {
namespace {

struct CurlBuf {
    uint8_t* data = nullptr;
    size_t size = 0;
    size_t limit = 1024 * 1024;
};

size_t curl_write_cb(char* ptr, size_t size, size_t nmemb, void* userdata) {
    auto* b = static_cast<CurlBuf*>(userdata);
    const size_t bytes = size * nmemb;
    if (!bytes || b->size + bytes > b->limit) return 0;
    auto* next = static_cast<uint8_t*>(std::realloc(b->data, b->size + bytes));
    if (!next) return 0;
    b->data = next;
    std::memcpy(b->data + b->size, ptr, bytes);
    b->size += bytes;
    return bytes;
}

bool download_https_url(const std::string& url, CurlBuf& out, const std::atomic<bool>& cancelled) {
    CURL* c = curl_easy_init();
    if (!c) return false;
    curl_easy_setopt(c, CURLOPT_URL, url.c_str());
    curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT_MS, 3000L);
    curl_easy_setopt(c, CURLOPT_TIMEOUT_MS, 7000L);
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_MAXREDIRS, 4L);
    curl_easy_setopt(c, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(c, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(c, CURLOPT_PROTOCOLS, static_cast<long>(CURLPROTO_HTTPS));
    curl_easy_setopt(c, CURLOPT_REDIR_PROTOCOLS, static_cast<long>(CURLPROTO_HTTPS));
    curl_easy_setopt(c, CURLOPT_USERAGENT, "SwitchLink/1.0");
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, curl_write_cb);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &out);
    curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(c, CURLOPT_XFERINFODATA, &cancelled);
    curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION,
        +[](void* userdata, curl_off_t, curl_off_t, curl_off_t, curl_off_t) -> int {
            return static_cast<const std::atomic<bool>*>(userdata)->load() ? 1 : 0;
        });
    const CURLcode rc = curl_easy_perform(c);
    long http_code = 0;
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &http_code);
    curl_easy_cleanup(c);
    return rc == CURLE_OK && http_code == 200 && out.size > 256 && out.data[0] == 0xFF && out.data[1] == 0xD8;
}

struct JpegErr { jpeg_error_mgr pub; jmp_buf setjmp_buffer; };
void jpeg_error_exit(j_common_ptr cinfo) {
    longjmp(reinterpret_cast<JpegErr*>(cinfo->err)->setjmp_buffer, 1);
}

} // namespace

std::string CoverLoader::cover_cache_path(uint64_t game_id) {
    const uint32_t app_id = static_cast<uint32_t>(game_id & 0xFFFFFFFFULL);
    return (std::filesystem::path(Platform::data_dir()) / "covers" / (std::to_string(app_id) + "_hd.jpg")).string();
}

bool CoverLoader::ensure_cover_cached(uint64_t game_id, const std::atomic<bool>& cancelled) {
    const uint32_t app_id = static_cast<uint32_t>(game_id & 0xFFFFFFFFULL);
    if (app_id == 0 || app_id > 0xFFFFFFu) return false;
    const std::string path = cover_cache_path(app_id);
    std::error_code ec;
    if (std::filesystem::exists(path, ec) && std::filesystem::file_size(path, ec) > 256) return true;
    std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ec);

    CurlBuf buf{};
    const std::string s = std::to_string(app_id);
    const std::string urls[3] = {
        "https://shared.steamstatic.com/store_item_assets/steam/apps/" + s + "/capsule_616x353.jpg",
        "https://shared.steamstatic.com/store_item_assets/steam/apps/" + s + "/header.jpg",
        "https://cdn.akamai.steamstatic.com/steam/apps/" + s + "/header.jpg"
    };
    bool ok = false;
    for (const auto& u : urls) {
        if (cancelled.load()) break;
        std::free(buf.data); buf = CurlBuf{};
        if (download_https_url(u, buf, cancelled)) { ok = true; break; }
    }
    if (ok) {
        const std::string tmp_path = path + ".tmp";
        bool wrote = false;
        if (FILE* f = std::fopen(tmp_path.c_str(), "wb")) {
            wrote = (std::fwrite(buf.data, 1, buf.size, f) == buf.size) && (std::fflush(f) == 0);
            std::fclose(f);
        }
        if (wrote) {
            std::filesystem::rename(tmp_path, path, ec);
            if (ec) {
                ec.clear();
                std::filesystem::remove(path, ec);
                ec.clear();
                std::filesystem::rename(tmp_path, path, ec);
            }
        }
        if (!wrote || ec) {
            std::filesystem::remove(tmp_path, ec);
            ok = false;
        }
    }
    std::free(buf.data);
    return ok;
}

bool CoverLoader::load_and_decode_cover(uint64_t game_id, int target_w, int target_h, DecodedCoverRGBA& out) {
    const std::string path = cover_cache_path(game_id);
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    std::fseek(f, 0, SEEK_END);
    const long fsz = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (fsz <= 256 || fsz > 1024 * 1024) { std::fclose(f); return false; }
    auto* jpg = static_cast<uint8_t*>(std::malloc(static_cast<size_t>(fsz)));
    if (!jpg || std::fread(jpg, 1, static_cast<size_t>(fsz), f) != static_cast<size_t>(fsz)) {
        std::fclose(f); std::free(jpg); return false;
    }
    std::fclose(f);
    if (jpg[0] != 0xFF || jpg[1] != 0xD8) { std::free(jpg); return false; }

    jpeg_decompress_struct cinfo{};
    JpegErr jerr{};
    uint8_t* rgb = nullptr;
    cinfo.err = jpeg_std_error(&jerr.pub);
    jerr.pub.error_exit = jpeg_error_exit;
    if (setjmp(jerr.setjmp_buffer)) {
        jpeg_destroy_decompress(&cinfo); std::free(rgb); std::free(jpg); return false;
    }
    jpeg_create_decompress(&cinfo);
    jpeg_mem_src(&cinfo, jpg, static_cast<unsigned long>(fsz));
    if (jpeg_read_header(&cinfo, TRUE) != JPEG_HEADER_OK ||
        cinfo.image_width == 0 || cinfo.image_height == 0 ||
        cinfo.image_width > 4096 || cinfo.image_height > 4096) {
        jpeg_destroy_decompress(&cinfo); std::free(jpg); return false;
    }
    cinfo.out_color_space = JCS_RGB;
    jpeg_start_decompress(&cinfo);
    if (cinfo.output_width == 0 || cinfo.output_height == 0 ||
        cinfo.output_width > 4096 || cinfo.output_height > 4096) {
        jpeg_destroy_decompress(&cinfo); std::free(jpg); return false;
    }
    const int src_w = static_cast<int>(cinfo.output_width), src_h = static_cast<int>(cinfo.output_height);
    const size_t row_stride = static_cast<size_t>(src_w) * 3u;
    rgb = static_cast<uint8_t*>(std::malloc(row_stride * static_cast<size_t>(src_h)));
    if (!rgb) { jpeg_destroy_decompress(&cinfo); std::free(jpg); return false; }
    while (cinfo.output_scanline < cinfo.output_height) {
        JSAMPROW row_ptr = rgb + row_stride * cinfo.output_scanline;
        jpeg_read_scanlines(&cinfo, &row_ptr, 1);
    }
    jpeg_finish_decompress(&cinfo);
    jpeg_destroy_decompress(&cinfo);
    std::free(jpg);

    const int dst_w = (target_w > 0) ? std::min(target_w, 2048) : src_w;
    const int dst_h = (target_h > 0) ? std::min(target_h, 2048) : src_h;
    out.width = dst_w; out.height = dst_h;
    std::vector<uint8_t> tmp(static_cast<size_t>(dst_w) * static_cast<size_t>(dst_h) * 4u);
    out.pixels.resize(tmp.size());

    const float src_asp = static_cast<float>(src_w) / src_h, dst_asp = static_cast<float>(dst_w) / dst_h;
    float crop_w = static_cast<float>(src_w), crop_h = static_cast<float>(src_h);
    if (src_asp > dst_asp) crop_w = src_h * dst_asp; else crop_h = src_w / dst_asp;
    const float cx0 = (src_w - crop_w) * 0.5f, cy0 = (src_h - crop_h) * 0.5f;

    for (int y = 0; y < dst_h; ++y) {
        const float fy = cy0 + ((y + 0.5f) / dst_h) * (crop_h - 1.0f);
        const int y0 = std::clamp(static_cast<int>(fy), 0, src_h - 1), y1 = std::min(y0 + 1, src_h - 1);
        const float wy = fy - y0;
        for (int x = 0; x < dst_w; ++x) {
            const float fx = cx0 + ((x + 0.5f) / dst_w) * (crop_w - 1.0f);
            const int x0 = std::clamp(static_cast<int>(fx), 0, src_w - 1), x1 = std::min(x0 + 1, src_w - 1);
            const float wx = fx - x0;
            const uint8_t* p00 = rgb + (static_cast<size_t>(y0) * src_w + x0) * 3u;
            const uint8_t* p10 = rgb + (static_cast<size_t>(y0) * src_w + x1) * 3u;
            const uint8_t* p01 = rgb + (static_cast<size_t>(y1) * src_w + x0) * 3u;
            const uint8_t* p11 = rgb + (static_cast<size_t>(y1) * src_w + x1) * 3u;
            const size_t d = (static_cast<size_t>(y) * dst_w + x) * 4u;
            for (int c = 0; c < 3; ++c) {
                const float top = p00[c] * (1.0f - wx) + p10[c] * wx;
                const float bot = p01[c] * (1.0f - wx) + p11[c] * wx;
                tmp[d + c] = static_cast<uint8_t>(std::clamp(top * (1.0f - wy) + bot * wy + 0.5f, 0.0f, 255.0f));
            }
            tmp[d + 3] = 255;
        }
    }
    std::free(rgb);
    for (int y = 0; y < dst_h; ++y) {
        const int yn = std::max(0, y - 1), ys = std::min(dst_h - 1, y + 1);
        for (int x = 0; x < dst_w; ++x) {
            const int xw = std::max(0, x - 1), xe = std::min(dst_w - 1, x + 1);
            const size_t d = (static_cast<size_t>(y) * dst_w + x) * 4u;
            for (int c = 0; c < 3; ++c) {
                const int v = tmp[d + c];
                const int avg = (tmp[(yn * dst_w + x) * 4u + c] + tmp[(ys * dst_w + x) * 4u + c] +
                                 tmp[(y * dst_w + xw) * 4u + c] + tmp[(y * dst_w + xe) * 4u + c]) >> 2;
                out.pixels[d + c] = static_cast<uint8_t>(std::clamp(v + ((v - avg) * 3) / 8, 0, 255));
            }
            out.pixels[d + 3] = 255;
        }
    }
    return true;
}

} // namespace switchlink
