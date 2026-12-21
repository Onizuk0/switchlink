#include "core/release_updater.hpp"
#include "core/shortcut_installer.hpp"

#include <curl/curl.h>
#include "core/logger.hpp"

#include <array>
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
using updater_detail::Version;
using updater_detail::compute_download_percent;
using updater_detail::matches_release;
using updater_detail::parse_version;
using updater_detail::replace_installed_nro;
namespace fs = std::filesystem;

struct TemporaryFile {
    fs::path path;
    ~TemporaryFile() {
        std::error_code ec;
        fs::remove(path, ec);
    }
};

UpdateStatus update(const std::atomic<bool>& cancelled,
                    std::atomic<UpdateStatus>& status,
                    std::atomic<int>& progress_percent,
                    Logger& logger) {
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
    progress_percent.store(0);
    status.store(UpdateStatus::Downloading);
    struct Output {
        std::ofstream stream;
        std::atomic<size_t> bytes{0};
        const std::atomic<bool>& cancelled;
        std::atomic<int>& progress_percent;
    } output{std::ofstream(download.path, std::ios::binary | std::ios::trunc), 0, cancelled, progress_percent};
    if (!output.stream) return fail("cannot open temporary NRO on SD");
    const std::string url = std::string(kReleases) + "download/" + tag + "/switchlink.nro";
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPGET, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 600L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 8192L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 20L);
    curl_easy_setopt(curl, CURLOPT_MAXFILESIZE_LARGE, static_cast<curl_off_t>(kMaxDownload));
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &output);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION,
        +[](void* state, curl_off_t dltotal, curl_off_t dlnow, curl_off_t, curl_off_t) {
            auto& file = *static_cast<Output*>(state);
            if (file.cancelled.load()) return 1;
            file.progress_percent.store(
                compute_download_percent(file.bytes.load(), static_cast<int64_t>(dltotal), static_cast<int64_t>(dlnow)));
            return 0;
        });
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &output);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, +[](char* data, size_t size, size_t count, void* state) -> size_t {
        auto& file = *static_cast<Output*>(state);
        const size_t bytes = size * count;
        const size_t cur_bytes = file.bytes.load();
        if (bytes > kMaxDownload - cur_bytes) return 0;
        file.stream.write(data, static_cast<std::streamsize>(bytes));
        if (!file.stream) return 0;
        file.bytes.store(cur_bytes + bytes);
        return bytes;
    });
    const CURLcode transfer = curl_easy_perform(curl);
    output.stream.close();
    if (transfer != CURLE_OK) return transfer_failed("download switchlink.nro", transfer);
    if (!output.stream) return fail("SD write failed");
    progress_percent.store(100);
    const size_t downloaded_bytes = output.bytes.load();
    if (!matches_release(download.path, downloaded_bytes, available))
        return fail("downloaded NRO did not match release " + tag);
    if (cancelled.load()) return UpdateStatus::Failed;

    std::string replace_err;
    if (!replace_installed_nro(installed, download.path, replace_err)) return fail(replace_err);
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
    progress_percent_.store(-1);
    status_.store(UpdateStatus::Checking);
    try {
        worker_ = std::thread([this, &logger]() {
            try {
                status_.store(update(cancelled_, status_, progress_percent_, logger));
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
