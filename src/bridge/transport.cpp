#include "bridge/transport.hpp"

#include <arpa/inet.h>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <fcntl.h>
#include <mutex>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#include <mbedtls/ssl.h>
#include <mbedtls/error.h>
#include <utility>
#include <mbedtls/version.h>
#include <mbedtls/platform_util.h>

namespace switchlink::bridge {
using namespace std::chrono;
using Clock = steady_clock;
using std::to_string;

namespace {
struct Timer {
    Clock::time_point start{};
    uint32_t intermediate = 0, final_ms = 0;

    static void set(void* ctx, uint32_t i, uint32_t f) {
        *static_cast<Timer*>(ctx) = {Clock::now(), i, f};
    }
    static int get(void* ctx) {
        auto& t = *static_cast<Timer*>(ctx);
        if (!t.final_ms) return -1;
        const auto elapsed = duration_cast<milliseconds>(Clock::now() - t.start).count();
        return elapsed >= t.final_ms ? 2 : elapsed >= t.intermediate ? 1 : 0;
    }
};

bool would_block(int error) {
    return error == EAGAIN || error == EWOULDBLOCK || error == EINTR;
}

struct DatagramIO {
    int fd = -1;
    Trace trace;
    bool handshaking = true;
    unsigned sent = 0, received = 0, empty = 0, retries = 0;

    static int dtls_send(void* ctx, const uint8_t* data, size_t size) {
        auto& io = *static_cast<DatagramIO*>(ctx);
        const int n = ::send(io.fd, data, size, 0);
        if (n < 0) {
            const int error = errno;
            if (would_block(error) || error == ENOBUFS || (io.handshaking && error == ECONNREFUSED)) {
                if (!io.retries++) io.trace.socket_error("UDP send retry", error);
                return MBEDTLS_ERR_SSL_WANT_WRITE;
            }
            io.trace.socket_error("UDP send", error);
            return MBEDTLS_ERR_SSL_INTERNAL_ERROR;
        }
        if (size_t(n) != size) return MBEDTLS_ERR_SSL_INTERNAL_ERROR;
        if (io.handshaking) {
            ++io.sent;
            if (size >= 25 && data[0] == MBEDTLS_SSL_MSG_HANDSHAKE && data[13] == MBEDTLS_SSL_HS_CLIENT_HELLO)
                io.trace("DTLS ClientHello sent packet=" + to_string(io.sent));
        }
        return n;
    }

    static int dtls_receive(void* ctx, uint8_t* data, size_t size) {
        auto& io = *static_cast<DatagramIO*>(ctx);
        // Zero-length UDP probes are not EOF. Limit the drain to keep cancellation responsive.
        for (int i=0; i<16; ++i) {
            int n = ::recv(io.fd, data, size, 0);
            if (n < 0) {
                const int error = errno;
                if (would_block(error)) return MBEDTLS_ERR_SSL_WANT_READ;
                if (io.handshaking && error == ECONNREFUSED) {
                    if (!io.retries++) io.trace.socket_error("UDP receive retry", error);
                    return MBEDTLS_ERR_SSL_WANT_READ;
                }
                io.trace.socket_error("UDP recv", error);
                return MBEDTLS_ERR_SSL_INTERNAL_ERROR;
            }
            if (!n) {
                if (!io.empty++) io.trace("UDP empty probe received");
                continue;
            }
            if (io.handshaking && ++io.received <= 12 && n >= 25 && data[0] == MBEDTLS_SSL_MSG_HANDSHAKE) {
                if (data[13] == MBEDTLS_SSL_HS_HELLO_VERIFY_REQUEST) io.trace("DTLS HelloVerifyRequest received");
                if (data[13] == MBEDTLS_SSL_HS_SERVER_HELLO) io.trace("DTLS ServerHello received");
            }
            return n;
        }
        return MBEDTLS_ERR_SSL_WANT_READ;
    }
};

int rng(void*, uint8_t* data, size_t size) {
    random_bytes({data, size});
    return 0;
}

bool waiting(int rc) { return rc == MBEDTLS_ERR_SSL_WANT_READ || rc == MBEDTLS_ERR_SSL_WANT_WRITE; }
} // namespace

struct Tunnel::State : DatagramIO {
    std::mutex mutex;
    bool first_send = true, first_receive = true;
    Timer timer;
    mbedtls_ssl_config config;
    mbedtls_ssl_context ssl;
    Reassembly reassembly;
    uint32_t seq = 0;

    explicit State(Trace log) {
        trace = std::move(log);
        mbedtls_ssl_config_init(&config);
        mbedtls_ssl_init(&ssl);
    }
    ~State() {
        if (fd != -1) ::close(fd);
        mbedtls_ssl_free(&ssl);
        mbedtls_ssl_config_free(&config);
    }

    bool tls_error(const char* stage, int rc) const {
        if (rc == 0) {
            trace(std::string(stage) + " closed by peer");
            return false;
        }
        char msg[192]{};
        mbedtls_strerror(rc, msg, sizeof(msg));
        trace(std::string(stage) + " mbedtls=" + to_string(rc) + " (" + msg + ")" +
              " handshake_tx=" + to_string(sent) + " rx=" + to_string(received) + " probes=" + to_string(empty));
        return false;
    }

    bool setup(const Key& key, bool pair) {
        trace("Mbed TLS " MBEDTLS_VERSION_STRING " DTLS 1.2 suite=0xCCAC MTU=1200");
        static const int suites[] = {MBEDTLS_TLS_ECDHE_PSK_WITH_CHACHA20_POLY1305_SHA256, 0};
        int rc = mbedtls_ssl_config_defaults(&config, MBEDTLS_SSL_IS_CLIENT,
                MBEDTLS_SSL_TRANSPORT_DATAGRAM, MBEDTLS_SSL_PRESET_DEFAULT);
        if (rc) return tls_error("DTLS config", rc);
        mbedtls_ssl_conf_ciphersuites(&config, suites);
        mbedtls_ssl_conf_rng(&config, rng, nullptr);
        mbedtls_ssl_conf_handshake_timeout(&config, 300, 2400);
        mbedtls_ssl_conf_dtls_anti_replay(&config, MBEDTLS_SSL_ANTI_REPLAY_ENABLED);
#if MBEDTLS_VERSION_MAJOR >= 3
        mbedtls_ssl_conf_min_tls_version(&config, MBEDTLS_SSL_VERSION_TLS1_2);
        mbedtls_ssl_conf_max_tls_version(&config, MBEDTLS_SSL_VERSION_TLS1_2);
#else
        mbedtls_ssl_conf_min_version(&config, MBEDTLS_SSL_MAJOR_VERSION_3, MBEDTLS_SSL_MINOR_VERSION_3);
        mbedtls_ssl_conf_max_version(&config, MBEDTLS_SSL_MAJOR_VERSION_3, MBEDTLS_SSL_MINOR_VERSION_3);
#endif
        Key psk{}, id{};
        if (!derive(key, "SLB1/id", id) || !derive(key, pair ? "SLB1/pair" : "SLB1/dtls", psk)) {
            trace("DTLS key derivation failed");
            return false;
        }
        const auto identity = std::string(pair ? "pair-" : "play-") + hex(Bytes(id).first(16));
        rc = mbedtls_ssl_conf_psk(&config, psk.data(), psk.size(),
            reinterpret_cast<const uint8_t*>(identity.data()), identity.size());
        mbedtls_platform_zeroize(psk.data(), psk.size());
        if (rc) return tls_error("DTLS PSK config", rc);
        rc = mbedtls_ssl_setup(&ssl, &config);
        if (rc) return tls_error("DTLS setup", rc);
        mbedtls_ssl_set_timer_cb(&ssl, &timer, Timer::set, Timer::get);
        mbedtls_ssl_set_bio(&ssl, static_cast<DatagramIO*>(this), dtls_send, dtls_receive, nullptr);
        mbedtls_ssl_set_mtu(&ssl, 1200);
        return true;
    }

    bool wait(int ms, int rc = MBEDTLS_ERR_SSL_WANT_READ) const {
        pollfd p{fd, static_cast<short>(rc == MBEDTLS_ERR_SSL_WANT_WRITE ? POLLOUT : POLLIN), 0};
        if (poll(&p, 1, ms) < 0) {
            if (errno == EINTR) return true;
            trace.socket_error("UDP poll", errno);
            return false;
        }
        if (p.revents & POLLNVAL) { trace("UDP poll invalid socket"); return false; }
        return true;
    }

    bool select_peer(sockaddr_in& peer, const std::atomic<bool>& cancel) const {
        if (::connect(fd, reinterpret_cast<sockaddr*>(&peer), sizeof(peer)) == 0) return true;
        const int error = errno;
        if (error != EINPROGRESS && error != EALREADY && !would_block(error)) {
            trace.socket_error("UDP connect", error);
            return false;
        }
        const auto until = Clock::now() + milliseconds(500);
        while (!cancel.load() && Clock::now() < until) {
            pollfd p{fd, POLLOUT, 0};
            const int rc = poll(&p, 1, 20);
            if (!rc || (rc < 0 && errno == EINTR)) continue;
            if (rc < 0) { trace.socket_error("UDP connect poll", errno); return false; }
            int pending = 0;
            socklen_t size = sizeof(pending);
            if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &pending, &size) < 0) {
                trace.socket_error("UDP SO_ERROR", errno);
                return false;
            }
            if (pending) { trace.socket_error("UDP connect", pending); return false; }
            if (p.revents & POLLOUT) return true;
        }
        trace(cancel.load() ? "UDP connect cancelled" : "UDP connect timeout");
        return false;
    }

    bool write_record(Bytes data, Clock::time_point deadline, const std::atomic<bool>* cancel = nullptr) {
        // On WANT_WRITE Mbed TLS must be called again with the exact same buffer.
        for (;;) {
            const int rc = mbedtls_ssl_write(&ssl, data.data(), data.size());
            if (rc == int(data.size())) return true;
            if (!waiting(rc)) return tls_error("DTLS write", rc);
            if (cancel && cancel->load()) return false;
            if (Clock::now() >= deadline) { trace("DTLS write timeout"); return false; }
            if (!wait(2, rc)) return false;
        }
    }
};

Tunnel::Tunnel(Resolver resolve, Trace trace)
    : resolve_(std::move(resolve)), state_(std::make_unique<State>(std::move(trace))) {
    adapter_.context = this;
    adapter_.send = [](void* ctx, bool discovery, const IHS_SocketAddress* target, const uint8_t* p, size_t n) {
        return static_cast<Tunnel*>(ctx)->send_packet(discovery, target->port, {p,n});
    };
    adapter_.receive = [](void* ctx, bool discovery, IHS_SocketAddress* source, uint8_t* p, size_t n) {
        return static_cast<Tunnel*>(ctx)->receive_packet(discovery, *source, {p,n});
    };
}
Tunnel::~Tunnel() = default;

bool Tunnel::connect(const Key& key, uint64_t host, uint64_t device, const IHS_IPAddress& logical_ip,
                     bool pair, const std::atomic<bool>& cancel) {
    auto& s = *state_;
    if (cancel.load() || !host || !device || logical_ip.family != IHS_IPAddressFamilyIPv4 || s.fd != -1) return false;
    logical_ip_ = logical_ip;
    s.fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s.fd < 0) { s.trace.socket_error("UDP socket", errno); return false; }
    int size = 1024 * 1024;
    if (setsockopt(s.fd, SOL_SOCKET, SO_RCVBUF, &size, sizeof(size)) < 0)
        s.trace.socket_error("UDP SO_RCVBUF", errno);
    sockaddr_in local{};
    local.sin_family = AF_INET;
    if (bind(s.fd, reinterpret_cast<sockaddr*>(&local), sizeof(local)) != 0) {
        s.trace.socket_error("UDP bind", errno);
        return false;
    }
    const int flags = fcntl(s.fd, F_GETFL, 0);
    if (flags < 0) s.trace.socket_error("UDP F_GETFL", errno);
    if (fcntl(s.fd, F_SETFL, (flags < 0 ? 0 : flags) | O_NONBLOCK) < 0) {
        s.trace.socket_error("UDP O_NONBLOCK", errno);
        return false;
    }
    s.trace("UDP bound, nonblocking");
    Endpoint target{};
    if (pair) {
        std::memcpy(target.ip.data(), logical_ip.v4.data, 4);
        target.port = kPairPort;
    } else if (!resolve_ || !resolve_(s.fd, key, cancel, target)) return false;
    if (cancel.load()) return false;
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    std::memcpy(&addr.sin_addr, target.ip.data(), 4);
    addr.sin_port = htons(target.port);
    if (!s.select_peer(addr, cancel)) return false;
    s.trace("UDP peer selected port=" + to_string(target.port));
    if (!s.setup(key, pair)) return false;
    const auto until = Clock::now() + seconds(6);
    while (true) {
        if (cancel.load()) { s.trace("DTLS cancelled"); return false; }
        if (Clock::now() >= until) return s.tls_error("DTLS handshake timeout", MBEDTLS_ERR_SSL_TIMEOUT);
        const int rc = mbedtls_ssl_handshake(&s.ssl);
        if (rc == 0) break;
        if (!waiting(rc)) return s.tls_error("DTLS handshake", rc);
        if (!s.wait(20, rc)) return false;
    }
    s.handshaking = false;
    s.trace(std::string("DTLS authenticated ") + mbedtls_ssl_get_version(&s.ssl) + " " +
            mbedtls_ssl_get_ciphersuite(&s.ssl) + " tx=" + to_string(s.sent) + " rx=" + to_string(s.received));

    // A valid READY for an earlier transmission can arrive after the next OPEN.
    // Keep challenges only for this handshake, never across connection attempts.
    std::array<uint8_t,25> hello{};
    hello[0] = pair ? kPair : kOpen;
    store64(hello.data()+1, host);
    store64(hello.data()+9, device);
    struct Attempt { std::array<uint8_t,8> challenge; Clock::time_point sent; };
    std::array<Attempt,10> attempts{};
    size_t count = 0;
    while (!cancel.load() && Clock::now() < until) {
        if (count < attempts.size() && (!count || Clock::now()-attempts[count-1].sent >= milliseconds(600))) {
            auto& attempt = attempts[count++];
            random_bytes(attempt.challenge);
            std::memcpy(hello.data()+17, attempt.challenge.data(), 8);
            attempt.sent = Clock::now();
            if (!s.write_record(hello, until, &cancel)) return false;
            s.trace(std::string(pair ? "PAIR" : "OPEN") + " sent attempt=" + to_string(count));
        }
        uint8_t reply[64];
        const int n = mbedtls_ssl_read(&s.ssl, reply, sizeof(reply));
        if (waiting(n)) {
            if (!s.wait(10, n)) return false;
            continue;
        }
        if (n <= 0) return s.tls_error("READY read", n);
        if (n != int(hello.size()) || reply[0] != kReady || std::memcmp(reply+1, hello.data()+1, 16)) {
            s.trace("READY rejected: length, type or IDs");
            return false;
        }
        for (size_t i=0; i<count; ++i) {
            if (std::memcmp(reply+17, attempts[i].challenge.data(), 8)) continue;
            initial_rtt_ = duration<double,std::milli>(Clock::now()-attempts[i].sent).count();
            s.trace("READY verified attempt=" + to_string(i+1) + " rtt_ms=" + to_string(initial_rtt_));
            return true;
        }
        s.trace("READY rejected: unknown challenge");
        return false;
    }
    s.trace(cancel.load() ? "READY cancelled" : "READY timeout");
    return false;
}

void Tunnel::set_session_port(uint16_t port) {
    // Called only after the discovery thread has joined.
    session_port_ = port;
    state_->first_send = state_->first_receive = true;
    state_->trace("Steam session port=" + to_string(port) + ", keeping DTLS socket");
}

bool Tunnel::send_packet(bool discovery, uint16_t port, Bytes data) {
    if (!port || port != (discovery ? kSteamPort : session_port_) ||
        data.empty() || data.size() > kDatagram) return false;
    auto& s = *state_;
    std::lock_guard lock(s.mutex);
    if (failed_.load()) return false;
    const auto seq = ++s.seq;
    std::array<uint8_t,kHeader+kChunk> buf;
    for (unsigned i = 0; i*kChunk < data.size(); ++i) {
        const auto n = fragment(buf, discovery ? kDiscovery : kSession, port, seq, data, i);
        if (!n || !s.write_record(Bytes(buf).first(n), Clock::now() + milliseconds(20))) {
            failed_.store(true);
            return false;
        }
    }
    if (std::exchange(s.first_send, false))
        s.trace(discovery ? "Steam discovery sent" : "Steam session packet sent");
    return true;
}

int Tunnel::receive_packet(bool discovery, IHS_SocketAddress& source, Buffer out) {
    auto& s = *state_;
    // Only the IHS reader waits. Never block controller writes on poll.
    std::unique_lock lock(s.mutex);
    if (failed_.load()) return -1;
    if (!mbedtls_ssl_check_pending(&s.ssl)) {
        lock.unlock();
        if (!s.wait(10)) { failed_.store(true); return -1; }
        lock.lock();
        if (failed_.load()) return -1;
    }
    std::array<uint8_t,1200> record;
    int n = mbedtls_ssl_read(&s.ssl, record.data(), record.size());
    if (waiting(n)) return 0;
    if (n <= 0) {
        s.tls_error("DTLS data read", n);
        failed_.store(true);
        return -1;
    }
    lock.unlock();
    source = {logical_ip_, discovery ? kSteamPort : session_port_};
    const auto now = duration_cast<milliseconds>(Clock::now().time_since_epoch()).count();
    const int size = s.reassembly.accept(Bytes(record).first(n), discovery ? kDiscovery : kSession, source.port, now, out);
    if (size && std::exchange(s.first_receive, false))
        s.trace(discovery ? "Steam discovery reply received" : "Steam session reply received");
    return size;
}
} // namespace switchlink::bridge
