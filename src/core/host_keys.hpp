#pragma once
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

namespace switchlink {
inline std::filesystem::path host_key_path(const std::filesystem::path& dir, uint64_t host) {
    return dir / ("host_" + std::to_string(host) + ".bin");
}

// The old device_identity.bin remains the fallback during migration.
inline bool read_host_key(const std::filesystem::path& dir, uint64_t host, uint64_t device, uint8_t (&key)[32]) {
    if (!host) return false;
    std::ifstream in(host_key_path(dir, host), std::ios::binary);
    uint64_t owner = 0;
    uint8_t bytes[32]{};
    if (!in.read(reinterpret_cast<char*>(&owner), sizeof(owner)) || owner != device ||
        !in.read(reinterpret_cast<char*>(bytes), sizeof(bytes))) return false;
    std::memcpy(key, bytes, sizeof(bytes));
    return true;
}

inline bool write_host_key(const std::filesystem::path& dir, uint64_t host, uint64_t device,
                           const uint8_t (&key)[32]) {
    if (!host) return false;
    uint8_t previous[32]{};
    if (read_host_key(dir, host, device, previous) && !std::memcmp(key, previous, sizeof(key))) return true;
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    const auto target = host_key_path(dir, host);
    const auto tmp = std::filesystem::path(target.string() + ".tmp");
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) return false;
    out.write(reinterpret_cast<const char*>(&device), sizeof(device));
    out.write(reinterpret_cast<const char*>(key), sizeof(key));
    out.flush();
    const bool ok = out.good();
    out.close();
    if (!ok) {
        std::filesystem::remove(tmp, ec);
        return false;
    }
    ec.clear();
    std::filesystem::rename(tmp, target, ec);
    if (ec) {
        ec.clear();
        std::filesystem::remove(target, ec);
        ec.clear();
        std::filesystem::rename(tmp, target, ec);
        if (ec) {
            std::filesystem::remove(tmp, ec);
            return false;
        }
    }
    return true;
}
} // namespace switchlink
