#include "core/release_updater.hpp"
#include "core/shortcut_installer.hpp"

#include <curl/curl.h>
#include "core/logger.hpp"

#include <array>
#include <charconv>
#include <cstdio>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>
#include <strings.h>

namespace switchlink {

namespace {
constexpr std::string_view kReleases = "https://github.com/Onizuk0/switchlink/releases/";
constexpr size_t kMaxDownload = 64 * 1024 * 1024;
using Version = std::array<unsigned, 3>;
namespace fs = std::filesystem;

bool parse_version(std::string_view text, Version& version) {
    if (text.starts_with('v')) text.remove_prefix(1);
    for (size_t i = 0; i < version.size(); ++i) {
        const size_t dot = text.find('.');
        const bool last = i + 1 == version.size();
        if (last != (dot == text.npos)) return false;
        const auto part = text.substr(0, dot);
        const auto result = std::from_chars(part.data(), part.data() + part.size(), version[i]);
        if (result.ec != std::errc{} || result.ptr != part.data() + part.size() || part.size() > 4) return false;
        if (!last) text.remove_prefix(dot + 1);
    }
    return true;
}

struct TemporaryFile {
    fs::path path;
    ~TemporaryFile() {
        std::error_code ec;
        fs::remove(path, ec);
    }
};

uint64_t read_le(const uint8_t* bytes, size_t size) {
    uint64_t value = 0;
    for (size_t i = 0; i < size; ++i) value |= static_cast<uint64_t>(bytes[i]) << (8 * i);
    return value;
}

bool matches_release(const fs::path& path, size_t size, const Version& version) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    std::array<uint8_t, 0x80> header;
    if (in.tellg() != static_cast<std::streamoff>(size) || !in.seekg(0) ||
        !in.read(reinterpret_cast<char*>(header.data()), header.size()) ||
        std::string_view(reinterpret_cast<const char*>(header.data() + 0x10), 4) != "NRO0") return false;
    const auto assets = read_le(header.data() + 0x18, 4);
    std::array<uint8_t, 0x38> asset_header;
    if (assets < header.size() || assets > size || size - assets < asset_header.size() ||
        !in.seekg(static_cast<std::streamoff>(assets)) ||
        !in.read(reinterpret_cast<char*>(asset_header.data()), asset_header.size()) ||
        std::string_view(reinterpret_cast<const char*>(asset_header.data()), 4) != "ASET") return false;
    for (size_t i = 8; i < asset_header.size(); i += 16) {
        const auto offset = read_le(asset_header.data() + i, 8);
        const auto length = read_le(asset_header.data() + i + 8, 8);
        if (offset < asset_header.size() || offset > size - assets || length > size - assets - offset) return false;
    }
    const auto nacp = assets + read_le(asset_header.data() + 24, 8);
    if (read_le(asset_header.data() + 32, 8) != 0x4000) return false;
    std::array<char, 16> field{};
    if (!in.seekg(static_cast<std::streamoff>(nacp)) || !in.read(field.data(), field.size()) ||
        std::string_view(field.data(), 11) != std::string_view("SwitchLink\0", 11)) return false;
    if (!in.seekg(static_cast<std::streamoff>(nacp + 0x3060)) || !in.read(field.data(), field.size())) return false;
    const std::string_view installed_version(field.data(), field.size());
    Version actual;
    const auto terminator = installed_version.find('\0');
    return terminator != installed_version.npos &&
           parse_version(installed_version.substr(0, terminator), actual) && actual == version;
}

UpdateStatus update(const std::atomic<bool>& cancelled, std::atomic<UpdateStatus>& status, Logger& logger) {
    auto fail = [&](const std::string& reason) {
        if (!cancelled.load()) logger.warn("Updater: " + reason);
        return UpdateStatus::Failed;
    };
    logger.info("Updater: checking GitHub releases from v" SWITCHLINK_VERSION);
    const fs::path installed = ShortcutInstaller::kTargetNroPath;
    Version current;
    if (!parse_version(SWITCHLINK_VERSION, current)) return fail("invalid build version");
    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> handle(curl_easy_init(), curl_easy_cleanup);
    if (!handle) return fail("curl initialization failed");
    CURL* curl = handle.get();
    std::array<char, CURL_ERROR_SIZE> error{};
    curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, error.data());
    auto transfer_failed = [&](const char* stage, CURLcode result) {
        long http = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http);
        return fail(std::string(stage) + " HTTP " + std::to_string(http) + ", curl " +
                    std::to_string(result) + " " + (error[0] ? error.data() : curl_easy_strerror(result)));
    };
    // devkitPro curl uses Horizon's native libnx trust store. CAINFO would
    // import an additional server certificate, not replace the system store.
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS, static_cast<long>(CURLPROTO_HTTPS));
    curl_easy_setopt(curl, CURLOPT_REDIR_PROTOCOLS, static_cast<long>(CURLPROTO_HTTPS));
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 8L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "SwitchLink/" SWITCHLINK_VERSION);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &cancelled);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION,
        +[](void* state, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
            return static_cast<const std::atomic<bool>*>(state)->load() ? 1 : 0;
        });
    const std::string latest = std::string(kReleases) + "latest";
    curl_easy_setopt(curl, CURLOPT_URL, latest.c_str());
    curl_easy_setopt(curl, CURLOPT_NOBODY, 1L);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 4L);
    curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);
    const auto check = curl_easy_perform(curl);
    if (check != CURLE_OK) return transfer_failed("release lookup", check);
    char* effective = nullptr;
    curl_easy_getinfo(curl, CURLINFO_EFFECTIVE_URL, &effective);
    const std::string tag_prefix = std::string(kReleases) + "tag/";
    if (!effective || strncasecmp(effective, tag_prefix.c_str(), tag_prefix.size()) != 0)
        return fail("expected a release tag in the GitHub redirect");
    const std::string tag = effective + tag_prefix.size();
    Version available;
    if (!parse_version(tag, available)) return fail("expected a vX.Y.Z release tag");
    logger.info("Updater: latest release " + tag);
    if (available <= current) return UpdateStatus::Current;

    // Checking the available version also works when launched from another path.
    // Only replace a known SwitchLink installation of the running version.
    std::error_code ec;
    const auto installed_size = fs::file_size(installed, ec);
    if (ec || installed_size > kMaxDownload || !matches_release(installed, installed_size, current))
        return fail("running version does not match " + installed.string());
    if (cancelled.load()) return UpdateStatus::Failed;
    const TemporaryFile download{installed.parent_path() / ".update-download.nro"};
    status.store(UpdateStatus::Downloading);
    struct Output {
        std::ofstream stream;
        size_t bytes = 0;
    } output{std::ofstream(download.path, std::ios::binary | std::ios::trunc)};
    if (!output.stream) return fail("cannot open temporary NRO on SD");
    const std::string url = std::string(kReleases) + "download/" + tag + "/switchlink.nro";
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPGET, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 150L);
    curl_easy_setopt(curl, CURLOPT_MAXFILESIZE_LARGE, static_cast<curl_off_t>(kMaxDownload));
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &output);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, +[](char* data, size_t size, size_t count, void* state) -> size_t {
        auto& file = *static_cast<Output*>(state);
        const size_t bytes = size * count;
        if (bytes > kMaxDownload - file.bytes) return 0;
        file.stream.write(data, static_cast<std::streamsize>(bytes));
        if (!file.stream) return 0;
        file.bytes += bytes;
        return bytes;
    });
    const CURLcode transfer = curl_easy_perform(curl);
    output.stream.close();
    if (transfer != CURLE_OK) return transfer_failed("download switchlink.nro", transfer);
    if (!output.stream) return fail("SD write failed");
    if (!matches_release(download.path, output.bytes, available))
        return fail("downloaded NRO did not match release " + tag);
    if (cancelled.load()) return UpdateStatus::Failed;

    const fs::path backup = installed.string() + ".previous";
    fs::remove(backup, ec);
    if (ec) return fail("cannot remove old backup: " + ec.message());
    fs::rename(installed, backup, ec);
    if (ec) return fail("cannot back up installed NRO: " + ec.message());
    fs::rename(download.path, installed, ec);
    if (ec) {
        fs::rename(backup, installed, ec);
        return fail(ec ? "restore failed, original saved as " + backup.string()
                       : "install failed, restored previous NRO");
    }
    logger.info("Updater: installed " + tag);
    return UpdateStatus::Installed;
}
} // namespace

ReleaseUpdater::~ReleaseUpdater() { stop(); }

void ReleaseUpdater::start(Logger& logger) {
    const auto current = status();
    if (current == UpdateStatus::Checking || current == UpdateStatus::Downloading ||
        current == UpdateStatus::Installed) return;
    if (worker_.joinable()) worker_.join();
    cancelled_.store(false);
    status_.store(UpdateStatus::Checking);
    try {
        worker_ = std::thread([this, &logger]() {
            try {
                status_.store(update(cancelled_, status_, logger));
            } catch (...) {
                logger.warn("Updater: unexpected error");
                status_.store(UpdateStatus::Failed);
            }
        });
    } catch (...) {
        logger.warn("Updater: worker startup failed");
        status_.store(UpdateStatus::Failed);
    }
}

void ReleaseUpdater::stop() {
    cancelled_.store(true);
    if (worker_.joinable()) worker_.join();
}

} // namespace switchlink
