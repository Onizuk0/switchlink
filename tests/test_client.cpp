#include "test_framework.hpp"
#include "core/config.hpp"
#include <array>
#include <cstring>
#include <filesystem>

using namespace switchlink;

extern "C" {
#include "client/client_pri.h"
#include "crypto.h"
#include "endianness.h"

// Capture a single timer and outbound packets so tests can drive the real
// discovery and pairing callbacks synchronously, without a Steam host.
struct IHS_TimerTask {
    IHS_TimerRunFunction* run;
    IHS_TimerEndFunction* cleanup;
    void* context;
    bool stopped;
};
struct IHS_Timer {
    IHS_TimerTask task{};
    uint32_t request_id{};
    std::array<uint8_t, 32> auth_key{};
    ERemoteDeviceAuthorizationResult confirmation = k_ERemoteDeviceAuthorizationInProgress;
    int key_updates = 0;
    ~IHS_Timer() {
        if (task.cleanup) task.cleanup(task.context);
    }
};
void IHS_BaseLock(IHS_Base*) {}
void IHS_BaseUnlock(IHS_Base*) {}
void IHS_BaseLog(IHS_Base*, IHS_LogLevel, const char*, const char*, ...) {}
IHS_TimerTask* IHS_TimerTaskStart(IHS_Timer* timer, IHS_TimerRunFunction* run,
                                  IHS_TimerEndFunction* end, uint64_t, void* context) {
    if (!timer) return nullptr;
    timer->task = {run, end, context, false};
    return &timer->task;
}
void* IHS_TimerTaskGetContext(IHS_TimerTask* task) { return task->context; }
void IHS_TimerTaskStopImmediate(IHS_TimerTask* task) {
    task->stopped = true;
    task->cleanup(task->context);
    task->context = nullptr;
    task->cleanup = nullptr;
}
void IHS_ClientUpdateSecretKey(IHS_Client* client, const uint8_t key[32]) {
    ++client->timers->key_updates;
    std::memcpy(client->base.secretKey, key, 32);
}
static IHS_SocketAddress g_last_sent_addr{};
static ERemoteClientBroadcastMsg g_last_sent_type{};
bool IHS_ClientSend(IHS_Client* client, IHS_SocketAddress address, ERemoteClientBroadcastMsg type,
                    ProtobufCMessage* message) {
    g_last_sent_addr = address;
    g_last_sent_type = type;
    if (type == k_ERemoteDeviceAuthorizationRequest) {
        const auto* req = reinterpret_cast<CMsgRemoteDeviceAuthorizationRequest*>(message);
        client->timers->request_id = req->request_id;
        if (req->auth_key.len != client->timers->auth_key.size()) return false;
        std::memcpy(client->timers->auth_key.data(), req->auth_key.data, req->auth_key.len);
    } else if (type == k_ERemoteDeviceAuthorizationConfirmed) {
        client->timers->confirmation = reinterpret_cast<CMsgRemoteDeviceAuthorizationConfirmed*>(message)->result;
    }
    return true;
}
bool IHS_ClientBroadcast(IHS_Client*, ERemoteClientBroadcastMsg, ProtobufCMessage*) { return true; }
}

SL_TEST("Discovery wire: PC (Steam 27036) and PC (ASL 27047 + ASL1 marker) both discovered") {
    std::vector<IHS_HostInfo> found;
    IHS_ClientDiscoveryCallbacks cbs{};
    cbs.discovered = +[](IHS_Client*, const IHS_HostInfo* host, void* ctx) {
        static_cast<std::vector<IHS_HostInfo>*>(ctx)->push_back(*host);
    };
    IHS_Client fake_client{};
    fake_client.callbacks.discovery = &cbs;
    fake_client.callbackContexts.discovery = &found;

    IHS_SocketAddress sender{};
    SL_EXPECT(IHS_IPAddressFromString(&sender.ip, "192.168.1.50"));
    sender.port = 27036;

    // 1. Malformed status packets (NULL message or NULL hostname) must never crash
    CMsgRemoteClientBroadcastHeader hdr = CMSG_REMOTE_CLIENT_BROADCAST_HEADER__INIT;
    hdr.has_msg_type = 1;
    hdr.msg_type = k_ERemoteClientBroadcastMsgStatus;
    hdr.has_client_id = 1;
    hdr.client_id = 10001;
    IHS_ClientDiscoveryCallback(&fake_client, &sender, &hdr, nullptr);
    SL_EXPECT(found.empty());

    CMsgRemoteClientBroadcastStatus no_name = CMSG_REMOTE_CLIENT_BROADCAST_STATUS__INIT;
    no_name.hostname = nullptr;
    IHS_ClientDiscoveryCallback(&fake_client, &sender, &hdr, &no_name.base);
    SL_EXPECT_EQ(found.size(), 1u);
    SL_EXPECT_EQ(std::string(found.back().hostname), "");
    found.clear();

    // 2. Steam host "PC" on 27036
    CMsgRemoteClientBroadcastStatus steam_st = CMSG_REMOTE_CLIENT_BROADCAST_STATUS__INIT;
    char steam_name[] = "PC";
    steam_st.hostname = steam_name;
    IHS_ClientDiscoveryCallback(&fake_client, &sender, &hdr, &steam_st.base);

    // 3. AnySteamLink host on same IP with connect_port=27047 and protobuf field #199 "ASL1"
    CMsgRemoteClientBroadcastHeader asl_hdr = CMSG_REMOTE_CLIENT_BROADCAST_HEADER__INIT;
    asl_hdr.has_msg_type = 1;
    asl_hdr.msg_type = k_ERemoteClientBroadcastMsgStatus;
    asl_hdr.has_client_id = 1;
    asl_hdr.client_id = 20002;

    CMsgRemoteClientBroadcastStatus asl_raw = CMSG_REMOTE_CLIENT_BROADCAST_STATUS__INIT;
    asl_raw.hostname = steam_name; // Even if user configured "PC" without "(ASL)", marker #199 appends " (ASL)"
    asl_raw.has_connect_port = 1;
    asl_raw.connect_port = 27047;
    std::vector<uint8_t> packed(cmsg_remote_client_broadcast_status__get_packed_size(&asl_raw));
    cmsg_remote_client_broadcast_status__pack(&asl_raw, packed.data());
    const uint8_t asl_tag[] = {0xBA, 0x0C, 0x04, 'A', 'S', 'L', '1'};
    packed.insert(packed.end(), std::begin(asl_tag), std::end(asl_tag));

    CMsgRemoteClientBroadcastStatus* unpacked_asl =
        cmsg_remote_client_broadcast_status__unpack(nullptr, packed.size(), packed.data());
    SL_EXPECT(unpacked_asl != nullptr);
    // Simulate arrival via periodic status broadcast where sender.port could even differ from connect_port
    IHS_SocketAddress relay_sender = sender;
    relay_sender.port = 27036;
    IHS_ClientDiscoveryCallback(&fake_client, &relay_sender, &asl_hdr, &unpacked_asl->base);
    cmsg_remote_client_broadcast_status__free_unpacked(unpacked_asl, nullptr);

    SL_EXPECT_EQ(found.size(), 2u);
    SL_EXPECT_EQ(std::string(found[0].hostname), "PC");
    SL_EXPECT_EQ(found[0].clientId, 10001u);
    SL_EXPECT_EQ(found[0].address.port, 27036u);
    SL_EXPECT_EQ(std::string(found[1].hostname), "PC (ASL)");
    SL_EXPECT_EQ(found[1].clientId, 20002u);
    SL_EXPECT_EQ(found[1].address.port, 27047u);

    // 4. Both hosts persist side-by-side with ports and independent connected_once state
    AppConfig cfg;
    for (const auto& h : found) {
        char* ip_s = IHS_IPAddressToString(&h.address.ip);
        cfg.upsert_saved_host(SavedHost{h.hostname, ip_s, h.clientId, false, false, {}, h.address.port});
        std::free(ip_s);
    }
    SL_EXPECT_EQ(cfg.saved_hosts.size(), 2u);
    SL_EXPECT(cfg.mark_host_connected_once("192.168.1.50", 10001u));
    SL_EXPECT(!cfg.mark_host_connected_once("192.168.1.50", 10001u));
    SL_EXPECT(cfg.mark_host_connected_once("192.168.1.50", 20002u));
    SL_EXPECT(!cfg.mark_host_connected_once("192.168.1.50", 20002u));

    const auto p = "/tmp/sl_test_cfg_asl_ports.ini";
    SL_EXPECT(cfg.save(p));
    AppConfig loaded;
    SL_EXPECT(loaded.load(p));
    std::filesystem::remove(p);
    SL_EXPECT_EQ(loaded.saved_hosts.size(), 2u);
    SL_EXPECT_EQ(loaded.find_saved_host("192.168.1.50", 10001u)->port, 27036u);
    SL_EXPECT_EQ(loaded.find_saved_host("192.168.1.50", 20002u)->port, 27047u);

    // 5. Direct custom port ping targets requested port
    SL_EXPECT(IHS_ClientDiscoveryPingAddressPort(&fake_client, "192.168.1.50", 27055));
    SL_EXPECT_EQ(g_last_sent_addr.port, 27055u);
    SL_EXPECT_EQ(static_cast<int>(g_last_sent_type), static_cast<int>(k_ERemoteClientBroadcastMsgDiscovery));
}

namespace {
struct Pairing {
    IHS_Client client{};
    IHS_Timer timer;
    IHS_HostInfo host{};
    CMsgRemoteClientBroadcastHeader header = CMSG_REMOTE_CLIENT_BROADCAST_HEADER__INIT;
    CMsgRemoteDeviceAuthorizationResponse response = CMSG_REMOTE_DEVICE_AUTHORIZATION_RESPONSE__INIT;
    int successes = 0, failures = 0;
    std::string retry_pin;
    static constexpr auto pin = "1234";

    Pairing() {
        static const IHS_ClientAuthorizationCallbacks callbacks = {
            nullptr,
            [](IHS_Client*, const IHS_HostInfo*, uint64_t, void* ctx) { ++static_cast<Pairing*>(ctx)->successes; },
            [](IHS_Client*, const IHS_HostInfo*, IHS_AuthorizationResult, void* ctx) { ++static_cast<Pairing*>(ctx)->failures; },
            [](IHS_Client*, const IHS_HostInfo*, const char* code, void* ctx) { static_cast<Pairing*>(ctx)->retry_pin = code; }
        };
        client.callbacks.authorization = &callbacks;
        client.callbackContexts.authorization = this;
        client.base.deviceId = 42;
        client.timers = &timer;
        host.address.port = 27036;
        header.has_msg_type = header.has_client_id = 1;
        header.msg_type = k_ERemoteDeviceAuthorizationResponse;
        header.client_id = host.clientId = 10;
        SL_EXPECT(IHS_ClientAuthorizationRequest(&client, &host, pin));
    }
    void receive(ERemoteDeviceAuthorizationResult result) {
        response.result = result;
        IHS_ClientAuthorizationCallback(&client, &host.address, &header, &response.base);
    }
};
}

SL_TEST("Pairing: failed verification keeps the same PIN and request until a valid reply arrives") {
    Pairing p;
    auto& timer = p.timer;
    SL_EXPECT(timer.task.run(0, timer.task.context) > 0);
    const auto id = timer.request_id;
    const auto key = timer.auth_key;
    SL_EXPECT(id != 0);
    p.receive(k_ERemoteDeviceAuthorizationInProgress);

    // Act as a local test peer using the agreed PIN and the library's own API.
    uint8_t priv[32], pub[32], peer[32], mask[32], secret[32], token[64], device[8];
    SL_EXPECT_EQ(IHS_CryptoRandomBytes(priv, sizeof(priv)), 0);
    SL_EXPECT_EQ(IHS_CryptoX25519PublicKey(priv, pub), 0);
    SL_EXPECT_EQ(IHS_CryptoSHA256(reinterpret_cast<const uint8_t*>(p.pin), std::strlen(p.pin), mask), 0);
    for (size_t i = 0; i < sizeof(pub); ++i) {
        peer[i] = key[i] ^ mask[i];
        pub[i] ^= mask[i];
    }
    SL_EXPECT_EQ(IHS_CryptoKeyExchange(priv, peer, secret), 0);
    auto reply = [&](uint64_t device_id) {
        IHS_WriteUInt64LE(device, device_id);
        size_t len = sizeof(token);
        SL_EXPECT_EQ(IHS_CryptoSymmetricEncrypt(device, sizeof(device), secret, sizeof(secret), token, &len), 0);
        p.response.has_auth_key = p.response.has_device_token = 1;
        p.response.auth_key = {sizeof(pub), pub};
        p.response.device_token = {len, token};
        p.receive(k_ERemoteDeviceAuthorizationSuccess);
    };
    reply(p.client.base.deviceId + 1);
    SL_EXPECT_EQ(timer.confirmation, k_ERemoteDeviceAuthorizationDenied);
    SL_EXPECT_EQ(p.retry_pin, p.pin);
    SL_EXPECT(!timer.task.stopped);
    SL_EXPECT(timer.task.run(1, timer.task.context) > 0);
    SL_EXPECT_EQ(timer.request_id, id);
    SL_EXPECT(timer.auth_key == key);

    // A missing key on a later response cannot complete a verified pairing.
    p.response.has_auth_key = p.response.has_device_token = 0;
    p.receive(k_ERemoteDeviceAuthorizationSuccess);
    SL_EXPECT(!timer.task.stopped && !p.failures && !p.successes && !timer.key_updates);
    reply(p.client.base.deviceId);
    SL_EXPECT_EQ(timer.confirmation, k_ERemoteDeviceAuthorizationSuccess);
    SL_EXPECT(timer.task.stopped && !p.failures);
    SL_EXPECT(!IHS_ClientAuthorizationCancel(&p.client));
    p.receive(k_ERemoteDeviceAuthorizationSuccess);
    SL_EXPECT_EQ(p.successes, 1);
    SL_EXPECT_EQ(timer.key_updates, 1);
    SL_EXPECT(std::memcmp(p.client.base.secretKey, secret, sizeof(secret)) == 0);
}

SL_TEST("Pairing: explicit denial, timeout and cancellation end the request and ignore late replies") {
    for (auto result : {k_ERemoteDeviceAuthorizationDenied, k_ERemoteDeviceAuthorizationTimedOut,
                        k_ERemoteDeviceAuthorizationCanceled}) {
        Pairing p;
        p.response.has_auth_key = 1;
        p.receive(k_ERemoteDeviceAuthorizationSuccess);
        SL_EXPECT_EQ(p.retry_pin, p.pin);
        p.receive(result);
        p.receive(result);
        SL_EXPECT(p.timer.task.stopped && p.failures == 1 && !p.successes && !p.timer.key_updates);
    }
    Pairing p;
    SL_EXPECT(IHS_ClientAuthorizationCancel(&p.client));
    SL_EXPECT_EQ(g_last_sent_type, k_ERemoteDeviceAuthorizationCancelRequest);
    p.receive(k_ERemoteDeviceAuthorizationSuccess);
    SL_EXPECT(p.timer.task.stopped && !p.failures && !p.successes && !p.timer.key_updates);
}
