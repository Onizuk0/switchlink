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

size_t curl_write_cb(char* ptr, size_t size, size_t count, void* userdata) {
    auto& out = *static_cast<std::vector<uint8_t>*>(userdata);
    constexpr size_t limit = 2 * 1024 * 1024;
    if (!size || count > (limit - out.size()) / size) return 0;
    out.insert(out.end(), ptr, ptr + size * count);
    return size * count;
}
} // namespace

bool CoverLoader::download(const std::string& url, std::vector<uint8_t>& out, const std::atomic<bool>& cancelled) {
    out.clear();
    if (cancelled.load()) return false;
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
#if LIBCURL_VERSION_NUM >= 0x075500
    curl_easy_setopt(c, CURLOPT_PROTOCOLS_STR, "https");
    curl_easy_setopt(c, CURLOPT_REDIR_PROTOCOLS_STR, "https");
#else
    curl_easy_setopt(c, CURLOPT_PROTOCOLS, static_cast<long>(CURLPROTO_HTTPS));
    curl_easy_setopt(c, CURLOPT_REDIR_PROTOCOLS, static_cast<long>(CURLPROTO_HTTPS));
#endif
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
    return rc == CURLE_OK && http_code == 200 && !out.empty();
}

namespace {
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

    std::vector<uint8_t> buf;
    const std::string s = std::to_string(app_id);
    const std::string urls[3] = {
        "https://shared.steamstatic.com/store_item_assets/steam/apps/" + s + "/capsule_616x353.jpg",
        "https://shared.steamstatic.com/store_item_assets/steam/apps/" + s + "/header.jpg",
        "https://cdn.akamai.steamstatic.com/steam/apps/" + s + "/header.jpg"
    };
    bool ok = false;
    for (const auto& u : urls) {
        if (cancelled.load()) break;
        if (download(u, buf, cancelled) && buf.size() > 256 && buf[0] == 0xff && buf[1] == 0xd8) { ok = true; break; }
    }
    if (ok) {
        const std::string tmp_path = path + ".tmp";
        bool wrote = false;
        if (FILE* f = std::fopen(tmp_path.c_str(), "wb")) {
            wrote = (std::fwrite(buf.data(), 1, buf.size(), f) == buf.size()) && (std::fflush(f) == 0);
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
    return ok;
}

bool CoverLoader::load_and_decode_cover(uint64_t game_id, DecodedCoverRGBA& out) {
    const std::string path = cover_cache_path(game_id);
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    std::fseek(f, 0, SEEK_END);
    const long fsz = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (fsz <= 256 || fsz > 1024 * 1024) { std::fclose(f); return false; }
    std::vector<uint8_t> jpg(static_cast<size_t>(fsz));
    const bool read = std::fread(jpg.data(), 1, jpg.size(), f) == jpg.size();
    std::fclose(f);
    return read && decode_jpeg(jpg, out);
}

bool CoverLoader::decode_jpeg(std::span<const uint8_t> jpg, DecodedCoverRGBA& out, bool square, bool original) {
    if (jpg.size() < 4 || jpg[0] != 0xFF || jpg[1] != 0xD8) return false;
    jpeg_decompress_struct cinfo{};
    JpegErr jerr{};
    cinfo.err = jpeg_std_error(&jerr.pub);
    jerr.pub.error_exit = jpeg_error_exit;
    if (setjmp(jerr.setjmp_buffer)) {
        jpeg_destroy_decompress(&cinfo); out = {}; return false;
    }
    jpeg_create_decompress(&cinfo);
    jpeg_mem_src(&cinfo, jpg.data(), static_cast<unsigned long>(jpg.size()));
    if (jpeg_read_header(&cinfo, TRUE) != JPEG_HEADER_OK ||
        cinfo.image_width == 0 || cinfo.image_height == 0 ||
        cinfo.image_width > 4096 || cinfo.image_height > 4096 ||
        (square && (cinfo.image_width != cinfo.image_height || cinfo.image_width > 512 || cinfo.image_width < 32))) {
        jpeg_destroy_decompress(&cinfo); return false;
    }
    // Keep Steam capsules at native resolution. Bound larger cached JPEGs
    // using libjpeg's uniform scaling so the entire image stays visible.
    cinfo.scale_num = 8;
    cinfo.scale_denom = 8;
    while (!original && !square && cinfo.scale_num > 1 &&
           (cinfo.image_width * cinfo.scale_num > capsule_width * 8 ||
            cinfo.image_height * cinfo.scale_num > capsule_height * 8)) {
        --cinfo.scale_num;
    }
    cinfo.out_color_space = JCS_EXT_RGBA;
    jpeg_start_decompress(&cinfo);
    out.width = static_cast<int>(cinfo.output_width);
    out.height = static_cast<int>(cinfo.output_height);
    const size_t stride = static_cast<size_t>(out.width) * 4u;
    out.pixels.resize(stride * out.height);
    while (cinfo.output_scanline < cinfo.output_height) {
        JSAMPROW row = out.pixels.data() + stride * cinfo.output_scanline;
        jpeg_read_scanlines(&cinfo, &row, 1);
    }
    jpeg_finish_decompress(&cinfo);
    jpeg_destroy_decompress(&cinfo);
    return true;
}

} // namespace switchlink
