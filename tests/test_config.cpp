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
