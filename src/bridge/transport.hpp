#pragma once
#include "bridge/rendezvous.hpp"
#include <atomic>
#include <memory>
extern "C" {
#include <ihslib/common.h>
}

namespace switchlink::bridge {
// The caller owns the tunnel across IHS_Client -> IHS_Session. It must outlive both workers.
class Tunnel {
public:
    using Resolver = std::function<bool(int, const Key&, const std::atomic<bool>&, Endpoint&)>;
    explicit Tunnel(Resolver resolve, Trace trace = {});
    ~Tunnel();
    Tunnel(const Tunnel&) = delete;
    Tunnel& operator=(const Tunnel&) = delete;

    // pair=true: contact the selected Steam host locally. Gameplay uses the supplied resolver.
    bool connect(const Key& key, uint64_t host, uint64_t device, const IHS_IPAddress& logical_ip,
                 bool pair, const std::atomic<bool>& cancel);
    void set_session_port(uint16_t port);
    const IHS_DatagramTransport* adapter() const { return &adapter_; }
    double initial_rtt() const { return initial_rtt_; }
    bool failed() const { return failed_.load(); }

private:
    struct State;
    Resolver resolve_;
    std::unique_ptr<State> state_;
    IHS_DatagramTransport adapter_{};
    IHS_IPAddress logical_ip_{};
    uint16_t session_port_ = 0;
    double initial_rtt_ = 0;
    std::atomic<bool> failed_{false};
    bool send_packet(bool discovery, uint16_t port, Bytes data);
    int receive_packet(bool discovery, IHS_SocketAddress& source, Buffer out);
};
} // namespace switchlink::bridge
