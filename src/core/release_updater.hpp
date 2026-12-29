#pragma once

#include "core/github_releases.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

namespace switchlink {

enum class UpdateStatus { Idle, Checking, AwaitingConfirmation, Downloading, Current, Installed, Failed };

class Logger;

namespace updater_detail {

// A preview approval is single-use and bound to the displayed release.
class ReleaseOffer {
public:
    UpdateStatus consider(const Version& current, const Release& release) {
        pending_.reset();
        if (release.version <= current) return UpdateStatus::Current;
        if (!release.needs_confirmation()) return UpdateStatus::Downloading;
        pending_ = release;
        return UpdateStatus::AwaitingConfirmation;
    }

    std::string label() const { return pending_ ? pending_->version.label() : std::string{}; }

    std::optional<Release> respond(bool accept) {
        auto release = std::exchange(pending_, std::nullopt);
        if (!accept) return {};
        return release;
    }

private:
    std::optional<Release> pending_;
};

inline uint64_t read_le(const uint8_t* bytes, size_t size) {
    uint64_t value = 0;
    for (size_t i = 0; i < size; ++i) value |= static_cast<uint64_t>(bytes[i]) << (8 * i);
    return value;
}

inline bool matches_release(std::istream& in, size_t size, const Version& version) {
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

inline bool matches_release(const std::filesystem::path& path, size_t size, const Version& version) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    return matches_release(in, size, version);
}

inline int compute_download_percent(size_t written_bytes, int64_t dl_total, int64_t dl_now) {
    if (written_bytes == 0) return 0;
    if (dl_total <= 0) return -1;
    const int64_t written = static_cast<int64_t>(
        written_bytes > static_cast<size_t>(dl_total) ? static_cast<size_t>(dl_total) : written_bytes);
    const int64_t reported = std::clamp<int64_t>(dl_now, 0, dl_total);
    const int64_t done = std::max(written, reported);
    return static_cast<int>((done * 100) / dl_total);
}

inline bool replace_installed_nro(const std::filesystem::path& installed,
                                  const std::filesystem::path& downloaded,
                                  std::string& error_reason) {
    std::error_code ec;
    const std::filesystem::path backup = installed.string() + ".previous";
    std::filesystem::remove(backup, ec);
    if (ec) {
        error_reason = "cannot remove old backup: " + ec.message();
        return false;
    }
    std::filesystem::rename(installed, backup, ec);
    if (ec) {
        error_reason = "cannot back up installed NRO: " + ec.message();
        return false;
    }
    std::filesystem::rename(downloaded, installed, ec);
    if (ec) {
        const std::string install_err = ec.message();
        std::error_code restore_ec;
        std::filesystem::rename(backup, installed, restore_ec);
        error_reason = restore_ec
            ? ("install failed (" + install_err + "), restore failed, original saved as " + backup.string())
            : ("install failed (" + install_err + "), restored previous NRO");
        return false;
    }
    return true;
}

} // namespace updater_detail

class ReleaseUpdater {
public:
    ~ReleaseUpdater();
    void start(Logger& logger);
    void respond(Logger& logger, bool accept);
    std::string pending_version() const {
        return status() == UpdateStatus::AwaitingConfirmation ? offer_.label() : std::string{};
    }
    void stop();
    UpdateStatus status() const { return status_.load(); }
    int progress_percent() const { return progress_percent_.load(); }

private:
    void run(Logger& logger, std::optional<updater_detail::Release> approved);
    // Owned by the worker until AwaitingConfirmation is published.
    updater_detail::ReleaseOffer offer_;
    std::atomic<UpdateStatus> status_{UpdateStatus::Idle};
    std::atomic<int> progress_percent_{-1};
    std::atomic<bool> cancelled_{false};
    std::thread worker_;
};

} // namespace switchlink
