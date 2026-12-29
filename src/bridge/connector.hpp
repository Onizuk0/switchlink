#pragma once
#include "bridge/transport.hpp"
#include "core/host_keys.hpp"

#include <mbedtls/platform_util.h>
#include <algorithm>
#include <thread>
#include <utility>

namespace switchlink::bridge {
// Main-thread owner. Workers never mutate the host list or credentials.
class Connector {
public:
    explicit Connector(const std::filesystem::path& dir, LogSink sink = {})
        : directory_(dir / "bridge"), sink_(std::move(sink)) {}
    ~Connector() { stop(); }

    bool linked(uint64_t host, uint64_t device) const {
        uint8_t key[32]{};
        bool valid = read_host_key(directory_, host, device, key);
        mbedtls_platform_zeroize(key, sizeof(key));
        return valid;
    }

    bool forget(uint64_t host) {
        std::error_code ec;
        std::filesystem::remove(host_key_path(directory_, host), ec);
        return !ec;
    }

    bool begin(uint64_t host, uint64_t device, const std::string& ip,
               std::string_view pairing_code = {}, bool lan_test = false) {
        IHS_IPAddress logical{};
        if (!host || !device || busy() || !IHS_IPAddressFromString(&logical, ip.c_str())) return false;
        if (lan_test && !pairing_code.empty()) return false;
        trace_ = Trace{sink_};
        trace_(lan_test ? "LAN test, bypassing STUN and ntfy" :
               pairing_code.empty() ? "Internet play" : "LAN pairing");
        host_ = host;
        device_ = device;
        pairing_ = !pairing_code.empty();
        if (pairing_) {
            if (!pairing_key(pairing_code, host, key_)) return false;
        } else {
            uint8_t saved[32]{};
            if (!read_host_key(directory_, host, device, saved)) {
                trace_("No matching Bridge credential");
                return false;
            }
            std::copy_n(saved, sizeof(saved), key_.begin());
            mbedtls_platform_zeroize(saved, sizeof(saved));
        }
        cancel_.store(false);
        done_.store(false);
        try {
            worker_ = std::thread([this,logical,lan_test] {
                try {
                    auto resolve = [logical,lan_test,trace=trace_](int fd, const Key& key,
                            const std::atomic<bool>& cancel, Endpoint& remote) {
                        if (!lan_test) return rendezvous(fd, key, cancel, remote, trace);
                        std::copy_n(logical.v4.data, 4, remote.ip.begin());
                        remote.port = kPlayPort;
                        return true;
                    };
                    auto candidate = std::make_unique<Tunnel>(resolve, trace_);
                    if (candidate->connect(key_, host_, device_, logical, pairing_, cancel_))
                        result_ = std::move(candidate);
                } catch (...) {
                    trace_("Connection worker failed");
                    result_.reset();
                }
                done_.store(true);
            });
        } catch (...) {
            stop();
            return false;
        }
        return true;
    }

    bool busy() const { return worker_.joinable(); }
    bool done() const { return busy() && done_.load(); }
    uint64_t host() const { return host_; }
    bool pairing() const { return pairing_; }

    std::unique_ptr<Tunnel> finish() {
        worker_.join();
        if (result_ && pairing_) {
            uint8_t saved[32]{};
            std::copy(key_.begin(), key_.end(), saved);
            if (!write_host_key(directory_, host_, device_, saved)) {
                trace_("Failed to save Bridge credential");
                result_.reset();
            }
            mbedtls_platform_zeroize(saved, sizeof(saved));
        }
        mbedtls_platform_zeroize(key_.data(), key_.size());
        return std::move(result_);
    }

    void stop() {
        cancel_.store(true);
        if (busy()) worker_.join();
        result_.reset();
        mbedtls_platform_zeroize(key_.data(), key_.size());
    }

private:
    std::filesystem::path directory_;
    LogSink sink_;
    Trace trace_{};
    uint64_t host_{}, device_{};
    bool pairing_ = false;
    Key key_{};
    std::thread worker_;
    std::atomic<bool> cancel_{false}, done_{false};
    std::unique_ptr<Tunnel> result_;
};
} // namespace switchlink::bridge
