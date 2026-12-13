#include "core/host_keys.hpp"
#include "test_framework.hpp"
#include "core/config.hpp"
#include <filesystem>
#include <fstream>

using namespace switchlink;

static std::string tmp_cfg(const char* tag) {
    return "/tmp/sl_test_cfg_" + std::string(tag) + ".ini";
}

SL_TEST("Config: default values match SwitchLink contract") {
    AppConfig c;
    SL_EXPECT(c.first_run);
    SL_EXPECT(!c.hotkeys_tutorial_shown);
    SL_EXPECT(!c.overlay_enabled);
    SL_EXPECT(c.codec == CodecPreference::HEVC);
    SL_EXPECT(c.launch_mode == StreamLaunchMode::BigPicture);
    SL_EXPECT(c.touch_input_enabled);
    SL_EXPECT_EQ(c.ui_sound_volume, 80);
    SL_EXPECT_EQ(AppConfig::kMinBitrateKbps, 2000);
    SL_EXPECT_EQ(AppConfig::kMaxBitrateKbps, 50000);
    SL_EXPECT_EQ(AppConfig::kLanguageCount, 8);
}

SL_TEST("Config: saved game profiles, reconnect, deadzones and host MAC round trip") {
    const auto path = tmp_cfg("v130_profiles");
    AppConfig original;
    original.auto_reconnect = false;
    original.left_stick_deadzone = 12;
    original.right_stick_deadzone = 18;
    original.upsert_saved_host({"PC", "192.168.1.23", 42, true, true, "02:11:22:33:44:55"});
    original.upsert_saved_host({"PC renamed", "192.168.1.24", 42});
    GameProfile game{253230, original.handheld, original.docked};
    game.handheld.set_fps_manual(30);
    game.docked.set_bitrate_manual(22000, true);
    original.save_game_profile(game);
    SL_EXPECT(original.save(path));

    AppConfig loaded;
    SL_EXPECT(loaded.load(path));
    std::filesystem::remove(path);
    SL_EXPECT(!loaded.auto_reconnect);
    SL_EXPECT_EQ(loaded.left_stick_deadzone, 12);
    SL_EXPECT_EQ(loaded.right_stick_deadzone, 18);
    const auto* host = loaded.find_saved_host("192.168.1.24");
    SL_EXPECT(host != nullptr);
    SL_EXPECT_EQ(host->wake_mac, "02:11:22:33:44:55");
    const auto* profile = loaded.find_game_profile(253230);
    SL_EXPECT(profile != nullptr);
    SL_EXPECT_EQ(profile->handheld.fps, 30);
    SL_EXPECT_EQ(profile->docked.bitrate_kbps, 22000);
    SL_EXPECT_EQ(loaded.handheld.fps, 60);
    loaded.remove_game_profile(253230);
    SL_EXPECT(loaded.find_game_profile(253230) == nullptr);
}

SL_TEST("Config: MAC validation and radial stick deadzones") {
    std::array<uint8_t, 6> mac{};
    SL_EXPECT(parse_mac_address("02-11-22-33-44-aB", mac));
    SL_EXPECT_EQ(static_cast<int>(mac.back()), 171);
    SL_EXPECT(!parse_mac_address("00:00:00:00:00:00", mac));
    SL_EXPECT(!parse_mac_address("ff:ff:ff:ff:ff:ff", mac));
    SL_EXPECT(!parse_mac_address("02/11/22/33/44/aB", mac));
    SL_EXPECT_EQ(apply_stick_deadzone(1500, -1500, 10)[0], 0);
    SL_EXPECT_EQ(apply_stick_deadzone(1500, -1500, 0)[1], -1500);
    SL_EXPECT_EQ(apply_stick_deadzone(0, 32767, 30)[1], 32767);
    SL_EXPECT(apply_stick_deadzone(25000, 0, 20)[0] < 25000);
}

SL_TEST("Config: handheld default preset is Medium 720p60 15Mbps") {
    AppConfig c;
    SL_EXPECT(c.handheld.preset == ProfilePreset::Medium);
    SL_EXPECT_EQ(c.handheld.width(), 1280);
    SL_EXPECT_EQ(c.handheld.height(), 720);
    SL_EXPECT_EQ(c.handheld.fps, 60);
    SL_EXPECT_EQ(c.handheld.bitrate_kbps, 15000);
    SL_EXPECT(c.handheld.filter == VideoFilter::Bilinear);
}

SL_TEST("Config: docked default preset is High 1080p60 30Mbps Lanczos2") {
    AppConfig c;
    SL_EXPECT(c.docked.preset == ProfilePreset::High);
    SL_EXPECT_EQ(c.docked.width(), 1920);
    SL_EXPECT_EQ(c.docked.height(), 1080);
    SL_EXPECT_EQ(c.docked.fps, 60);
    SL_EXPECT_EQ(c.docked.bitrate_kbps, 30000);
    SL_EXPECT(c.docked.filter == VideoFilter::Lanczos2);
}

SL_TEST("Config: handheld Low preset") {
    StreamProfile p; p.apply_preset(ProfilePreset::Low, false);
    SL_EXPECT_EQ(p.width(), 1280); SL_EXPECT_EQ(p.height(), 720);
    SL_EXPECT_EQ(p.fps, 30); SL_EXPECT_EQ(p.bitrate_kbps, 8000);
    SL_EXPECT(p.host_quality == QualityPreset::Fast);
}

SL_TEST("Config: handheld High preset uses 900p supersampling") {
    StreamProfile p; p.apply_preset(ProfilePreset::High, false);
    SL_EXPECT_EQ(p.width(), 1600); SL_EXPECT_EQ(p.height(), 900);
    SL_EXPECT_EQ(p.fps, 60); SL_EXPECT_EQ(p.bitrate_kbps, 22000);
    SL_EXPECT(p.filter == VideoFilter::Lanczos2);
}

SL_TEST("Config: handheld VeryHigh preset uses 1080p Lanczos2Sharp") {
    StreamProfile p; p.apply_preset(ProfilePreset::VeryHigh, false);
    SL_EXPECT_EQ(p.width(), 1920); SL_EXPECT_EQ(p.height(), 1080);
    SL_EXPECT_EQ(p.bitrate_kbps, 35000);
    SL_EXPECT(p.filter == VideoFilter::Lanczos2Sharp);
    SL_EXPECT(p.host_quality == QualityPreset::Beautiful);
}

SL_TEST("Config: docked Low preset") {
    StreamProfile p; p.apply_preset(ProfilePreset::Low, true);
    SL_EXPECT_EQ(p.width(), 1920); SL_EXPECT_EQ(p.height(), 1080);
    SL_EXPECT_EQ(p.fps, 30); SL_EXPECT_EQ(p.bitrate_kbps, 12000);
}

SL_TEST("Config: docked Medium preset") {
    StreamProfile p; p.apply_preset(ProfilePreset::Medium, true);
    SL_EXPECT_EQ(p.width(), 1920); SL_EXPECT_EQ(p.height(), 1080);
    SL_EXPECT_EQ(p.fps, 60); SL_EXPECT_EQ(p.bitrate_kbps, 20000);
}

SL_TEST("Config: docked VeryHigh preset uses 1440p 50Mbps Lanczos2Sharp") {
    StreamProfile p; p.apply_preset(ProfilePreset::VeryHigh, true);
    SL_EXPECT_EQ(p.width(), 2560); SL_EXPECT_EQ(p.height(), 1440);
    SL_EXPECT_EQ(p.fps, 60); SL_EXPECT_EQ(p.bitrate_kbps, 50000);
    SL_EXPECT(p.filter == VideoFilter::Lanczos2Sharp);
}

SL_TEST("Config: clamp forbids 1440p on handheld") {
    StreamProfile p; p.resolution = StreamResolution::Res1440p; p.clamp(false);
    SL_EXPECT(p.resolution == StreamResolution::Res1080p);
}

SL_TEST("Config: clamp forbids 720p and 900p on docked") {
    StreamProfile p1; p1.resolution = StreamResolution::Res720p; p1.clamp(true);
    SL_EXPECT(p1.resolution == StreamResolution::Res1080p);
    StreamProfile p2; p2.resolution = StreamResolution::Res900p; p2.clamp(true);
    SL_EXPECT(p2.resolution == StreamResolution::Res1080p);
}

SL_TEST("Config: clamp bitrate bounds and preserves Auto (-1)") {
    StreamProfile p;
    p.bitrate_kbps = 500; p.clamp(false); SL_EXPECT_EQ(p.bitrate_kbps, 2000);
    p.bitrate_kbps = 999999; p.clamp(false); SL_EXPECT_EQ(p.bitrate_kbps, 50000);
    p.bitrate_kbps = -1; p.clamp(false); SL_EXPECT_EQ(p.bitrate_kbps, -1);
}

SL_TEST("Config: clamp fps snaps to 30 or 60") {
    StreamProfile p;
    p.fps = 15; p.clamp(false); SL_EXPECT_EQ(p.fps, 30);
    p.fps = 45; p.clamp(false); SL_EXPECT_EQ(p.fps, 30);
    p.fps = 46; p.clamp(false); SL_EXPECT_EQ(p.fps, 60);
    p.fps = 120; p.clamp(false); SL_EXPECT_EQ(p.fps, 60);
}

SL_TEST("Config: manual setters switch preset to Custom") {
    StreamProfile p; p.apply_preset(ProfilePreset::High, false);
    p.set_fps_manual(30); SL_EXPECT(p.preset == ProfilePreset::Custom);
    p.apply_preset(ProfilePreset::High, false);
    p.set_bitrate_manual(25000, false); SL_EXPECT(p.preset == ProfilePreset::Custom);
    p.apply_preset(ProfilePreset::High, false);
    p.set_filter_manual(VideoFilter::Bilinear); SL_EXPECT(p.preset == ProfilePreset::Custom); SL_EXPECT(!p.lanczos);
    p.apply_preset(ProfilePreset::High, false);
    p.set_host_quality_manual(QualityPreset::Fast); SL_EXPECT(p.preset == ProfilePreset::Custom);
    p.apply_preset(ProfilePreset::High, false);
    p.set_resolution_manual(StreamResolution::Res720p, false); SL_EXPECT(p.preset == ProfilePreset::Custom);
}

SL_TEST("Config: clamp language_index and ui_sound_volume") {
    AppConfig c;
    c.language_index = -5; c.ui_sound_volume = -20; c.clamp();
    SL_EXPECT_EQ(c.language_index, 0); SL_EXPECT_EQ(c.ui_sound_volume, 0);
    c.language_index = 99; c.ui_sound_volume = 500; c.clamp();
    SL_EXPECT_EQ(c.language_index, 7); SL_EXPECT_EQ(c.ui_sound_volume, 100);
}

SL_TEST("Config: upsert_saved_host deduplicates by IP and client_id") {
    AppConfig c;
    c.upsert_saved_host({"PC-A", "192.168.1.10", 1001, false, false});
    c.upsert_saved_host({"PC-A-New", "192.168.1.10", 1001, true, false});
    SL_EXPECT_EQ(c.saved_hosts.size(), 1u);
    SL_EXPECT_EQ(c.saved_hosts[0].hostname, "PC-A-New");
    SL_EXPECT(c.saved_hosts[0].paired);
    c.upsert_saved_host({"PC-A-DHCP", "192.168.1.25", 1001, false, true});
    SL_EXPECT_EQ(c.saved_hosts.size(), 1u);
    SL_EXPECT_EQ(c.saved_hosts[0].ip, "192.168.1.25");
    SL_EXPECT(c.saved_hosts[0].paired);
    SL_EXPECT(c.saved_hosts[0].connected_once);
}

SL_TEST("Config: mark_host_connected_once returns true only once") {
    AppConfig c;
    c.upsert_saved_host({"PC", "10.0.0.5", 42, true, false});
    SL_EXPECT(c.mark_host_connected_once("10.0.0.5"));
    SL_EXPECT(!c.mark_host_connected_once("10.0.0.5"));
    SL_EXPECT(!c.mark_host_connected_once("10.0.0.5"));
}

SL_TEST("Config: upsert_recent_game ordering, deduplication and cap=12") {
    AppConfig c;
    for (uint64_t i = 1; i <= 15; ++i) c.upsert_recent_game(i, "Game " + std::to_string(i), 777);
    SL_EXPECT_EQ(c.recent_games.size(), 12u);
    SL_EXPECT_EQ(c.recent_games[0].game_id, 15u);
    c.upsert_recent_game(10, "Game 10 Updated", 777);
    SL_EXPECT_EQ(c.recent_games.size(), 12u);
    SL_EXPECT_EQ(c.recent_games[0].game_id, 10u);
    SL_EXPECT_EQ(c.recent_games[0].title, "Game 10 Updated");
}

SL_TEST("Config: recent_games_for_selected filters by host_client_id and caps at 4") {
    AppConfig c;
    c.upsert_saved_host({"PC1", "10.0.0.1", 111, true, true});
    c.upsert_saved_host({"PC2", "10.0.0.2", 222, true, true});
    for (uint64_t i = 1; i <= 6; ++i) c.upsert_recent_game(i, "G1_" + std::to_string(i), 111);
    c.upsert_recent_game(99, "G2_only", 222);
    c.selected_host_ip = "10.0.0.1";
    auto g1 = c.recent_games_for_selected();
    SL_EXPECT_EQ(g1.size(), 4u);
    for (const auto& g : g1) SL_EXPECT_EQ(g.host_client_id, 111u);
    c.selected_host_ip = "10.0.0.2";
    auto g2 = c.recent_games_for_selected();
    SL_EXPECT_EQ(g2.size(), 1u);
    SL_EXPECT_EQ(g2[0].game_id, 99u);
}

SL_TEST("Config: full save/load round-trip preserves all fields") {
    const std::string p = tmp_cfg("roundtrip");
    AppConfig a;
    a.first_run = false; a.hotkeys_tutorial_shown = true; a.language_index = 4;
    a.codec = CodecPreference::H264; a.launch_mode = StreamLaunchMode::Desktop;
    a.overlay_enabled = true; a.fec_enabled = true; a.low_latency_video = true;
    a.low_latency_audio = true; a.fast_vsync_input = true; a.touch_input_enabled = false;
    a.ui_sound_volume = 40;
    a.handheld.set_resolution_manual(StreamResolution::Res900p, false);
    a.handheld.set_bitrate_manual(-1, false);
    a.handheld.set_filter_manual(VideoFilter::Lanczos2Sharp);
    a.docked.apply_preset(ProfilePreset::VeryHigh, true);
    a.selected_host_ip = "192.168.0.77";
    a.upsert_saved_host({"My|Bad;Host\nName", "192.168.0.77", 55555, true, true});
    a.upsert_recent_game(292030, "Witcher|3;Wild\nHunt", 55555);
    SL_EXPECT(a.save(p));

    AppConfig b;
    SL_EXPECT(b.load(p));
    std::filesystem::remove(p);
    SL_EXPECT(!b.first_run); SL_EXPECT(b.hotkeys_tutorial_shown); SL_EXPECT_EQ(b.language_index, 4);
    SL_EXPECT(b.codec == CodecPreference::H264); SL_EXPECT(b.launch_mode == StreamLaunchMode::Desktop);
    SL_EXPECT(b.overlay_enabled); SL_EXPECT(b.fec_enabled); SL_EXPECT(b.low_latency_video);
    SL_EXPECT(b.low_latency_audio); SL_EXPECT(b.fast_vsync_input); SL_EXPECT(!b.touch_input_enabled);
    SL_EXPECT_EQ(b.ui_sound_volume, 40);
    SL_EXPECT_EQ(b.handheld.bitrate_kbps, -1);
    SL_EXPECT(b.handheld.filter == VideoFilter::Lanczos2Sharp);
    SL_EXPECT(b.docked.resolution == StreamResolution::Res1440p);
    SL_EXPECT_EQ(b.saved_hosts.size(), 1u);
    SL_EXPECT(b.saved_hosts[0].hostname.find('|') == std::string::npos);
    SL_EXPECT(b.saved_hosts[0].hostname.find(';') == std::string::npos);
    SL_EXPECT_EQ(b.recent_games.size(), 1u);
    SL_EXPECT_EQ(b.recent_games[0].game_id, 292030u);
    SL_EXPECT(b.recent_games[0].title.find('|') == std::string::npos);
}

SL_TEST("Config: legacy migration & corrupt ini fuzz resistance") {
    const std::string p = tmp_cfg("corrupt");
    {
        std::ofstream f(p);
        f << "# comment\n; comment\ngarbage_line_no_eq\n=noname\n"
          << "language_index=99999999999999999999999\n"
          << "ui_sound_volume=abc\n"
          << "bitrate_kbps=27000\n"
          << "last_host_ip=192.168.50.2\n"
          << "handheld_fps=notanumber\n"
          << "recent_games=bad|data|here;123|notnum|Title\n";
    }
    AppConfig c;
    SL_EXPECT(c.load(p));
    std::filesystem::remove(p);
    SL_EXPECT_EQ(c.handheld.bitrate_kbps, 27000);
    SL_EXPECT_EQ(c.selected_host_ip, "192.168.50.2");
    SL_EXPECT_EQ(c.saved_hosts.size(), 1u);
    SL_EXPECT(c.language_index >= 0 && c.language_index < AppConfig::kLanguageCount);
    SL_EXPECT(c.ui_sound_volume >= 0 && c.ui_sound_volume <= 100);
}

SL_TEST("Config: enum string conversions round-trip") {
    SL_EXPECT(AppConfig::codec_from_string(AppConfig::codec_to_string(CodecPreference::HEVC)) == CodecPreference::HEVC);
    SL_EXPECT(AppConfig::codec_from_string(AppConfig::codec_to_string(CodecPreference::H264)) == CodecPreference::H264);
    SL_EXPECT(AppConfig::codec_from_string(AppConfig::codec_to_string(CodecPreference::Auto)) == CodecPreference::Auto);
    SL_EXPECT(AppConfig::preset_from_string(AppConfig::preset_to_string(ProfilePreset::VeryHigh)) == ProfilePreset::VeryHigh);
    SL_EXPECT(AppConfig::launch_mode_from_string(AppConfig::launch_mode_to_string(StreamLaunchMode::Desktop)) == StreamLaunchMode::Desktop);
    SL_EXPECT(AppConfig::quality_from_string(AppConfig::quality_to_string(QualityPreset::Fast)) == QualityPreset::Fast);
    SL_EXPECT(AppConfig::resolution_from_string("1440p", true) == StreamResolution::Res1440p);
    SL_EXPECT(AppConfig::resolution_from_string("1440p", false) == StreamResolution::Res1080p);
    SL_EXPECT(AppConfig::resolution_from_string("720p", true) == StreamResolution::Res1080p);
    SL_EXPECT(AppConfig::resolution_from_string("900p", false) == StreamResolution::Res900p);
}

SL_TEST("Discovery: same IP, different hosts, independent pairing and selection") {
    for (bool reversed : {true, false}) {
        AppConfig c;
        SavedHost steam{"PC", "192.0.2.10", 11, true, true};
        SavedHost asl{"PC (ASL)", steam.ip, 22, false, false};
        c.upsert_saved_host(reversed ? asl : steam);
        c.upsert_saved_host(reversed ? steam : asl);
        SL_EXPECT_EQ(c.saved_hosts.size(), 2u);
        c.select_host(asl);
        SL_EXPECT(!c.selected_host()->paired);
        SL_EXPECT(c.mark_host_connected_once(asl.ip));
        SL_EXPECT(!c.matches_selection(steam));
        SL_EXPECT(c.matches_selection(asl));
        const auto path = tmp_cfg("two_hosts");
        SL_EXPECT(c.save(path));
        AppConfig loaded;
        SL_EXPECT(loaded.load(path));
        std::filesystem::remove(path);
        SL_EXPECT_EQ(loaded.selected_host()->client_id, 22u);
        SL_EXPECT(loaded.find_saved_host(steam.ip, 11)->paired);
        asl.ip = "192.0.2.11";
        loaded.upsert_saved_host(asl);
        SL_EXPECT_EQ(loaded.selected_host_ip, asl.ip);
        SL_EXPECT_EQ(loaded.saved_hosts.size(), 2u);
        SL_EXPECT(loaded.selected_host()->connected_once);
    }
}

SL_TEST("Discovery: manual IP acquires an ID without erasing a known host") {
    AppConfig c;
    const std::string ip = "192.0.2.4";
    c.upsert_saved_host({ip, ip, 0});
    c.upsert_saved_host({"PC", ip, 1, true});
    c.upsert_saved_host({"PC (ASL)", ip, 2});
    c.upsert_saved_host({ip, ip, 0});
    SL_EXPECT_EQ(c.saved_hosts.size(), 2u);
    SL_EXPECT_EQ(c.find_saved_host(ip, 1)->hostname, "PC");
    SL_EXPECT(!c.find_saved_host(ip, 2)->paired);
}

SL_TEST("Config: forgetting one host preserves another on the same IP across restart") {
    AppConfig config;
    const SavedHost steam{"PC", "192.0.2.8", 11, true, true, "00:11:22:33:44:55"};
    const SavedHost asl{"PC (ASL)", steam.ip, 22, true, true};
    config.upsert_saved_host(steam);
    config.upsert_saved_host(asl);
    config.upsert_recent_game(44, "Game", steam.client_id);
    config.upsert_recent_game(44, "Game", asl.client_id);
    config.select_host(asl);
    SL_EXPECT(config.forget_host(asl));
    SL_EXPECT(!config.forget_host(asl));

    const auto path = tmp_cfg("forget_host");
    SL_EXPECT(config.save(path));
    AppConfig restored;
    SL_EXPECT(restored.load(path));
    SL_EXPECT(restored.selected_host());
    SL_EXPECT_EQ(restored.selected_host_id, steam.client_id);
    SL_EXPECT_EQ(restored.selected_host()->wake_mac, steam.wake_mac);
    SL_EXPECT(restored.selected_host()->paired);
    SL_EXPECT(restored.find_saved_host(asl.ip, asl.client_id) == nullptr);
    SL_EXPECT(restored.forgotten_host_ids.contains(asl.client_id));
    SL_EXPECT_EQ(restored.recent_games.size(), 1u);
    SL_EXPECT_EQ(restored.recent_games.front().host_client_id, steam.client_id);

    SL_EXPECT(restored.forget_host(steam));
    SL_EXPECT(restored.save(path));
    AppConfig empty;
    SL_EXPECT(empty.load(path));
    std::filesystem::remove(path);
    SL_EXPECT(empty.saved_hosts.empty());
    SL_EXPECT(empty.selected_host_ip.empty());
    SL_EXPECT(empty.last_host_ip.empty());
}

SL_TEST("Pairing: independent host keys survive a re-pair and reject a different device") {
    char folder[] = "/tmp/sl-host-keys-XXXXXX";
    SL_EXPECT(mkdtemp(folder) != nullptr);
    uint8_t a[32]{1}, b[32]{2}, loaded[32]{};
    SL_EXPECT(write_host_key(folder, 11, 5, a));
    SL_EXPECT(write_host_key(folder, 22, 5, b));
    a[0] = 3;
    SL_EXPECT(write_host_key(folder, 11, 5, a));
    SL_EXPECT(read_host_key(folder, 22, 5, loaded));
    SL_EXPECT_EQ(loaded[0], 2);
    SL_EXPECT(!read_host_key(folder, 11, 6, loaded));
    SL_EXPECT_EQ(loaded[0], 2);
    SL_EXPECT(read_host_key(folder, 11, 5, loaded));
    SL_EXPECT_EQ(loaded[0], 3);
    std::filesystem::remove_all(folder);
}

SL_TEST("Discovery: alternating Steam and ASL replies cannot redirect a connection") {
    AppConfig c;
    const SavedHost steam{"ixenet", "192.0.2.8", 11};
    const SavedHost asl{"ixenet (ASL)", steam.ip, 22};
    SL_EXPECT(AppConfig::matches_discovery(0, "", asl));
    SL_EXPECT(AppConfig::matches_discovery(0, steam.ip, steam));
    SL_EXPECT(!AppConfig::matches_discovery(0, "192.0.2.9", asl));
    for (const auto& selected : {steam, asl}) {
        c.select_host(selected);
        for (const auto& reply : {asl, steam, asl, steam}) {
            c.upsert_saved_host(reply);
            SL_EXPECT_EQ(AppConfig::matches_discovery(c.selected_host_id, c.selected_host_ip, reply),
                         selected.client_id == reply.client_id);
        }
        SL_EXPECT_EQ(c.saved_hosts.size(), 2u);
        SL_EXPECT_EQ(c.selected_host()->hostname, selected.hostname);
    }
}

extern "C" {
#include "client/client_pri.h"
void IHS_BaseLock(IHS_Base*) {}
void IHS_BaseUnlock(IHS_Base*) {}
void IHS_BaseLog(IHS_Base*, IHS_LogLevel, const char*, const char*, ...) {}
IHS_TimerTask* IHS_TimerTaskStart(IHS_Timer*, IHS_TimerRunFunction*, IHS_TimerEndFunction*, uint64_t, void*) {
    return nullptr;
}
static IHS_SocketAddress g_last_sent_addr{};
static ERemoteClientBroadcastMsg g_last_sent_type{};
bool IHS_ClientSend(IHS_Client*, IHS_SocketAddress address, ERemoteClientBroadcastMsg type, ProtobufCMessage*) {
    g_last_sent_addr = address;
    g_last_sent_type = type;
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

    const auto p = tmp_cfg("asl_ports");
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

SL_TEST("Connection PIN: 4 to 8 ASCII digits accepted, invalid PINs rejected") {
    SL_EXPECT(AppConfig::is_valid_stream_pin("1234"));
    SL_EXPECT(AppConfig::is_valid_stream_pin("000000"));
    SL_EXPECT(AppConfig::is_valid_stream_pin("87654321"));
    SL_EXPECT(!AppConfig::is_valid_stream_pin(""));
    SL_EXPECT(!AppConfig::is_valid_stream_pin("123"));
    SL_EXPECT(!AppConfig::is_valid_stream_pin("123456789"));
    SL_EXPECT(!AppConfig::is_valid_stream_pin("12a4"));
    SL_EXPECT(!AppConfig::is_valid_stream_pin("12 4"));
}
