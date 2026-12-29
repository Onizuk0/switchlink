#include "test_framework.hpp"
#include "core/game_icon.hpp"
#include "core/i18n.hpp"
#include "core/platform.hpp"
#include "core/shortcut_package.hpp"
#include "core/shortcut_options.hpp"
#include "ui/settings_layout.hpp"

#include <cstring>
#include <filesystem>
#include <fstream>
#include <mbedtls/sha256.h>

using namespace switchlink;
using shortcut::Bytes;

// CoverLoader also contains the SD cache for landscape capsules.
std::string Platform::data_dir() { return "build-switch/host-tests/stream-cache"; }

static Bytes read_icon(const std::string& name) {
    std::ifstream in(name, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

static uint64_t number(const Bytes& b, size_t offset, size_t size = 8) {
    uint64_t value = 0;
    for (size_t i = 0; i < size; ++i) value |= uint64_t(b.at(offset + i)) << (i * 8);
    return value;
}

static void expect_digest(const Bytes& src, size_t off, size_t len, const Bytes& dst, size_t hash) {
    uint8_t sum[32]{};
    SL_EXPECT(off + len <= src.size() && hash + 32 <= dst.size());
    SL_EXPECT(mbedtls_sha256(src.data() + off, len, sum, 0) == 0);
    SL_EXPECT(std::memcmp(sum, dst.data() + hash, 32) == 0);
}

SL_TEST("Shortcuts: host identity survives IP reuse, recent deletion, config reload and host removal") {
    AppConfig c;
    c.upsert_saved_host({"PC1", "192.168.1.1", 101, true, true});
    c.upsert_saved_host({"PC2", "192.168.1.1", 202, true, true});
    c.select_host(c.saved_hosts.back());
    c.upsert_recent_game(620, "Portal 2", 101);
    c.upsert_recent_game(620, "Portal 2", 202);
    c.game_shortcuts = {{GameShortcut::prefix + 0x2000, c.recent_games[0], 32},
                        {GameShortcut::prefix + 0x4000, c.recent_games[1], 512}};
    c.stream_volume = 37;
    SL_EXPECT(c.remove_recent(c.recent_games.back()));
    SL_EXPECT_EQ(c.recent_games.size(), 1u);
    const auto path = "/tmp/switchlink_shortcut_roundtrip.ini";
    SL_EXPECT(c.save(path));
    AppConfig restored;
    SL_EXPECT(restored.load(path));
    std::filesystem::remove(path);
    SL_EXPECT_EQ(restored.game_shortcuts.size(), 2u);
    SL_EXPECT_EQ(restored.stream_volume, 37);
    const auto* target = restored.shortcut_by_id(GameShortcut::prefix + 0x4000);
    SL_EXPECT(target && target->game.host_client_id == 101 && target->icon_size == 512);
    SL_EXPECT_EQ(restored.shortcut_for(202, 620)->icon_size, 32);
    restored.upsert_saved_host({"PC1", "192.168.1.15", 101, true, true});
    SL_EXPECT(restored.select_shortcut_host(*target));
    SL_EXPECT_EQ(restored.selected_host_ip, "192.168.1.15");
    SL_EXPECT(restored.forget_host(*restored.selected_host()));
    SL_EXPECT(!restored.select_shortcut_host(*target));
    SL_EXPECT(!GameShortcut::valid_id(0x010053574c4b2000ULL));
}

SL_TEST("Shortcuts: retain game title punctuation across multiple saves without splitting records") {
    const std::string title = "STEINS;GATE | 変奏曲 |s;=";
    const auto path = "/tmp/switchlink_titles_roundtrip.ini";
    AppConfig c;
    c.upsert_recent_game(12, "Next game", 5);
    c.upsert_recent_game(57, title, 5);
    c.game_shortcuts.push_back({GameShortcut::prefix, c.recent_games.front(), 32});
    for (int i = 0; i < 2; ++i) {
        SL_EXPECT(c.save(path));
        AppConfig loaded;
        SL_EXPECT(loaded.load(path));
        SL_EXPECT_EQ(loaded.recent_games.size(), 2u);
        SL_EXPECT_EQ(loaded.recent_games.front().title, title);
        SL_EXPECT_EQ(loaded.recent_games.back().title, "Next game");
        SL_EXPECT_EQ(loaded.game_shortcuts.at(0).game.title, title);
        c = std::move(loaded);
    }
    std::filesystem::remove(path);
}

SL_TEST("Shortcuts: 32px DIB and PNG frames, alpha badge, JPEG and corrupt offsets") {
    const auto hash = std::string(40, 'a');
    SL_EXPECT_EQ(game_icon::asset_hash("{\"clienticon\" : \"" + hash + "\"}", "clienticon"), hash);
    SL_EXPECT(game_icon::asset_hash("{\"icon\":\"../invalid\"}", "icon").empty());
    auto png = read_icon("assets/ico_512x512.png");
    uint32_t start = 38 + 40 + 32 * 32 * 4, size = png.size();
    Bytes ico(start + png.size());
    ico[2] = 1; ico[4] = 2; ico[6] = ico[7] = 32;
    ico[14] = 40; ico[15] = 16; ico[18] = 38;
    ico[38] = 40; ico[42] = 32; ico[46] = 64; ico[50] = 1; ico[52] = 32;
    for (size_t i = 78; i < start; i += 4) { ico[i+2] = 255; ico[i+3] = 255; }
    const auto frame = game_icon::decode(ico);
    SL_EXPECT_EQ(frame.width, 32);
    SL_EXPECT_EQ(frame.pixels.at(0), 255);
    Bytes mark(64 * 64 * 4, 0);
    for (size_t i = 0; i < mark.size(); i += 4) mark[i+1] = mark[i+3] = 255;
    const auto small = game_icon::decode(game_icon::compose(frame, mark));
    SL_EXPECT_EQ(small.height, 256);
    SL_EXPECT(small.pixels.at(0) > 230 && small.pixels.at((230 * 256 + 230) * 4 + 1) > 230);
    const auto plain = game_icon::decode(game_icon::compose(frame, {}));
    SL_EXPECT_EQ(plain.width, 256);
    SL_EXPECT(plain.pixels.at((230 * 256 + 230) * 4) > 230 && plain.pixels.at((230 * 256 + 230) * 4 + 1) < 20);
    SL_EXPECT(game_icon::compose(frame, std::span(mark).first(4)).empty());
    std::memcpy(ico.data() + 30, &size, 4);
    std::memcpy(ico.data() + 34, &start, 4);
    std::memcpy(ico.data() + start, png.data(), png.size());
    SL_EXPECT_EQ(game_icon::decode(ico).width, 512);
    ico[37] = 0xff;
    SL_EXPECT_EQ(game_icon::decode(ico).width, 32);
    ico[21] = 0xff;
    SL_EXPECT_EQ(game_icon::decode(ico).width, 0);
}

SL_TEST("Shortcuts: generated HOME packages have matching IDs, RomFS sizes, titles and integrity tables") {
    GameShortcut entry{GameShortcut::prefix + 0x1234000, {698780, 42, "Тест ゲーム"}, 0};
    const auto badge = read_icon("build-switch/romfs/shortcut_badge.rgba");
    SL_EXPECT_EQ(badge.size(), 8 + 64 * 64 * 4u);
    auto frame = game_icon::decode(read_icon("assets/ico_512x512.png"));
    const auto jpeg = game_icon::compose(frame, std::span(badge).subspan(8));
    SL_EXPECT(!jpeg.empty());
    auto identity = [](void*, unsigned char*) {};
    shortcut::Package app;
    SL_EXPECT(shortcut::build_package(app, nullptr, {}, identity, nullptr));
    for (const auto& icon : {Bytes{}, jpeg, Bytes(90000, 0x5a)}) {
        shortcut::Package p;
        SL_EXPECT(shortcut::build_package(p, &entry, icon, identity, nullptr));
        const auto& control = p.content[1];
        const auto& meta = p.content[2];
        for (const auto& piece : p.content) {
            SL_EXPECT_EQ(number(piece, 0x210), entry.program_id);
            SL_EXPECT_EQ(number(piece, 0x208), piece.size());
            SL_EXPECT_EQ(number(piece, 0x244, 4) * 512, piece.size());
            expect_digest(piece, 0x400, 512, piece, 0x280);
        }
        for (int i : {0, 2}) {
            const auto& part = p.content[i];
            expect_digest(part, 0xe00, number(part, 0x448), part, 0xc00);
            expect_digest(part, 0xc00, 32, part, 0x408);
        }
        SL_EXPECT_EQ(number(p.content[0], 0x11a0), entry.program_id);
        SL_EXPECT_EQ(number(meta, 0xe68), entry.program_id);
        SL_EXPECT_EQ(number(meta, 0xe88), entry.program_id + 0x800);
        expect_digest(meta, 0xe68, 160, meta, 0xe68 + 160);
        expect_digest(control, 0, control.size(), meta, 0xe68 + 48 + 56);
        for (int lang = 0; lang < 16; ++lang)
            SL_EXPECT_EQ(std::string(reinterpret_cast<const char*>(control.data() + 0x14e00 + lang * 768)), entry.game.title);
        const size_t rom = 0xc00 + number(control, 0x418 + 24 * 5);
        const size_t files = rom + number(control, rom + 56);
        SL_EXPECT_EQ(files + number(control, rom + 64), rom + number(control, 0x418 + 24 * 5 + 8));
        const size_t record = files + number(control, files + 4, 4);
        const size_t offset = rom + number(control, rom + 72) + number(control, record + 8);
        const size_t len = number(control, record + 16);
        const auto expected = icon.empty() ? read_icon("build-switch/icon_256.jpg") : icon;
        SL_EXPECT_EQ(len, expected.size());
        SL_EXPECT(offset + len <= files && !std::memcmp(control.data() + offset, expected.data(), len));
        for (size_t i = 0; i < 6; ++i) {
            const size_t level = 0xc00 + number(control, 0x418 + 24 * i);
            const size_t end = level + number(control, 0x418 + 24 * i + 8);
            const size_t parent = i ? level - 0x4000 : 0x4c8;
            for (size_t j = level; j < end; j += 0x4000)
                expect_digest(control, j, 0x4000, control, parent + (j - level) / 0x4000 * 32);
        }
    }
}

SL_TEST("Settings: all tile paths have icons and translations, B restores focus, grid wraps") {
    I18n lang;
    for (auto page : {SettingsTab::Root, SettingsTab::App, SettingsTab::Game}) {
        const auto tiles = settings::tiles(page);
        SL_EXPECT_EQ(tiles.size(), page == SettingsTab::App ? 6u : page == SettingsTab::Root ? 4u : 3u);
        for (size_t i = 0; i < tiles.size(); ++i) {
            const auto tile = tiles[i];
            for (int l = 0; l < I18n::kLangCount; ++l) {
                lang.set_language(l);
                SL_EXPECT(!lang.tr(tile.label).empty());
            }
            SL_EXPECT(std::filesystem::exists(std::string("build-switch/romfs/icons/") + tile.icon + ".rgba"));
            if (tile.action != SettingsTab::RemoveRecent && tile.action != SettingsTab::AddGame) {
                const auto back = settings::parent(tile.action, page == SettingsTab::Game);
                SL_EXPECT(back.page == page && back.focus == int(i));
            }
        }
    }
    SL_EXPECT_EQ(settings::move_tile(SettingsTab::App, 2, 0, 1), 5);
    SL_EXPECT_EQ(settings::move_tile(SettingsTab::App, 3, -1, 0), 5);
    SL_EXPECT(settings::parent(SettingsTab::Docked, true).page == SettingsTab::Game);
}

SL_TEST("Settings: both HOME actions use the add_to_home icon and language keeps its own icon") {
    const auto app = settings::tiles(SettingsTab::App);
    SL_EXPECT(app[0].action == SettingsTab::Language);
    SL_EXPECT_EQ(std::string(app[0].icon), "language");
    SL_EXPECT(app[3].action == SettingsTab::AddApplication);
    SL_EXPECT_EQ(std::string(app[3].icon), "add_to_home");
    const auto game = settings::tiles(SettingsTab::Game);
    SL_EXPECT(game[1].action == SettingsTab::AddGame);
    SL_EXPECT_EQ(std::string(game[1].icon), "add_to_home");
    I18n ru;
    ru.set_language(1);
    SL_EXPECT_EQ(ru.tr(app[3].label), "Добавить на главный экран");
}

SL_TEST("Steam SetIcon: bind by PC, decode square data, upgrade only, keep 512px sources") {
    const auto badge = read_icon("build-switch/romfs/shortcut_badge.rgba");
    std::atomic<bool> cancel{false};
    const RecentGame target{0x100001234ULL, 12345, "Non-Steam game"};
    auto fetch = [&](int size, uint64_t host = 12345) {
        auto g = target;
        g.host_client_id = host;
        return game_icon::fetch(g, size, std::span(badge).subspan(8), cancel);
    };
    const auto cache = std::filesystem::path(Platform::data_dir()) / "icons" / "12345_4294971956.rgba";
    std::filesystem::remove(cache);
    SL_EXPECT_EQ(fetch(0).native_size, 0);
    const game_icon::StreamIcon low{12345, target.game_id, 32, Bytes(32 * 32 * 4, 238)};
    SL_EXPECT(game_icon::store_stream(low));
    SL_EXPECT(game_icon::has_better_stream_icon({0, target, 0}));
    SL_EXPECT(!game_icon::has_better_stream_icon({0, target, 32}));
    SL_EXPECT_EQ(fetch(0).native_size, 32);
    SL_EXPECT_EQ(fetch(0, 54321).native_size, 0);
    SL_EXPECT_EQ(fetch(32).native_size, 0);
    SL_EXPECT(game_icon::store_stream({12345, target.game_id, 512, read_icon("assets/ico_512x512.png")}));
    SL_EXPECT(game_icon::has_better_stream_icon({0, target, 32}));
    SL_EXPECT(!game_icon::store_stream(low));
    SL_EXPECT_EQ(fetch(32).native_size, 512);
    SL_EXPECT_EQ(fetch(512).native_size, 0);
    SL_EXPECT(game_icon::decode_stream(32, Bytes(10, 0)).pixels.empty());
    SL_EXPECT(game_icon::decode_stream(512, Bytes(32*32*4, 0)).pixels.empty());
    std::filesystem::remove(cache);
}

SL_TEST("HOME: default white, original navy and black affect only transparent pixels") {
    DecodedCoverRGBA image{32, 32, Bytes(32 * 32 * 4)};
    for (int i = 0; i < 32 * 32; ++i) {
        image.pixels[4*i] = 255;
        image.pixels[4*i+3] = i % 32 < 10 ? 0 : (i % 32 < 20 ? 128 : 255);
    }
    const Bytes badge(64 * 64 * 4);
    const auto white = game_icon::decode(game_icon::compose(image, badge));
    const auto dark = game_icon::decode(game_icon::compose(image, badge, IconBackground::Original));
    const auto black = game_icon::decode(game_icon::compose(image, badge, IconBackground::Black));
    for (int c = 0; c < 3; ++c) {
        SL_EXPECT(white.pixels.at(c) >= 253);
        SL_EXPECT(black.pixels.at(c) <= 2);
        constexpr int navy[] = {10, 16, 28};
        SL_EXPECT(std::abs(dark.pixels.at(c) - navy[c]) <= 3);
        SL_EXPECT(std::abs(white.pixels.at(220 * 4 + c) - black.pixels.at(220 * 4 + c)) <= 2);
    }
    SL_EXPECT(std::abs(white.pixels.at(120 * 4 + 1) - 127) <= 3);
    SL_EXPECT(black.pixels.at(120 * 4 + 1) <= 3);
}

SL_TEST("HOME: color selection survives reload per PC and keeps legacy shortcuts readable") {
    const auto path = "/tmp/switchlink_icon_colors.ini";
    AppConfig config;
    config.game_shortcuts = {
        {GameShortcut::prefix, {1, 23, "Legacy"}, 256},
        {GameShortcut::prefix + 0x2000, {1, 24, "Same game"}, 512, IconBackground::Black},
        {GameShortcut::prefix + 0x4000, {1, 25, "Same game"}, 512, IconBackground::White},
        {GameShortcut::prefix + 0x6000, {1, 26, "Same game"}, 512, IconBackground::Original}
    };
    SL_EXPECT(config.save(path));
    std::ofstream(path, std::ios::app) << "game_shortcut_bg=" << GameShortcut::prefix << " 999\n";
    AppConfig restored;
    SL_EXPECT(restored.load(path));
    std::filesystem::remove(path);
    SL_EXPECT_EQ(restored.game_shortcuts.size(), 4u);
    for (const auto& item : config.game_shortcuts) {
        const auto* result = restored.shortcut_for(item.game.host_client_id, item.game.game_id);
        SL_EXPECT(result && result->background == item.background && result->game.title == item.game.title);
    }
}

SL_TEST("HOME: recompose from a cached 512px source without a size upgrade or a downgrade") {
    const RecentGame game{0x100000123ULL, 87, "Local game"};
    const auto cache = std::filesystem::path(Platform::data_dir()) / "icons" /
                       ("87_" + std::to_string(game.game_id) + ".rgba");
    std::filesystem::remove(cache);
    const Bytes badge(64 * 64 * 4);
    const std::atomic<bool> cancel{false};
    auto repaint = [&](IconBackground bg) { return game_icon::fetch(game, 512, badge, cancel, bg, true); };
    SL_EXPECT(game_icon::store_stream({87, game.game_id, 32, Bytes(32 * 32 * 4, 128)}));
    SL_EXPECT(repaint(IconBackground::White).jpeg.empty());
    Bytes pixels(512 * 512 * 4);
    pixels.back() = 255;
    SL_EXPECT(game_icon::store_stream({87, game.game_id, 512, pixels}));
    SL_EXPECT(game_icon::fetch(game, 512, badge, cancel).jpeg.empty());
    const auto art = repaint(IconBackground::White);
    SL_EXPECT_EQ(art.native_size, 512);
    SL_EXPECT_EQ(std::string(art.source), "stream");
    SL_EXPECT_EQ(art.transparent_pixels, 512u * 512u - 1);
    SL_EXPECT_EQ(art.partial_alpha_pixels, 0u);
    SL_EXPECT(game_icon::decode(art.jpeg).pixels.at(0) > 250);
    SL_EXPECT(game_icon::decode(repaint(IconBackground::Black).jpeg).pixels.at(0) < 5);
    std::filesystem::remove(cache);
}

SL_TEST("HOME: 256px ICO with mixed alpha and AND mask retains transparent corners through packaging") {
    constexpr size_t side = 256, bitmap = side * side * 4, mask = side * side / 8;
    Bytes ico(22 + 40 + bitmap + mask);
    auto put = [&](size_t offset, uint32_t v, int n) {
        for (int i = 0; i < n; ++i) ico[offset + i] = (v >> (8*i)) & 255;
    };
    put(2, 1, 2);
    put(4, 1, 2);
    put(10, 1, 2);
    put(12, 32, 2);
    put(14, 40 + bitmap + mask, 4);
    put(18, 22, 4);
    put(22, 40, 4);
    put(26, side, 4);
    put(30, side*2, 4);
    put(34, 1, 2);
    put(36, 32, 2);
    for (size_t i = 0; i < side*side; ++i) {
        const size_t x = i % side, y = i / side;
        const bool corner = x < 24 || x >= 232 || y < 24 || y >= 232;
        auto* pixel = ico.data() + 62 + i*4;
        pixel[0] = 28; pixel[1] = 16; pixel[2] = 10;
        pixel[3] = corner ? 0 : (x < 30 ? 128 : 254);
        if (corner) ico[62 + bitmap + i/8] |= 128 >> (i%8);
    }
    const auto image = game_icon::decode(ico);
    SL_EXPECT_EQ(image.width, 256);
    SL_EXPECT_EQ(image.pixels.at(3), 0);
    const Bytes badge(64*64*4);
    const auto jpeg = game_icon::compose(image, badge, IconBackground::White);
    const auto decoded = game_icon::decode(jpeg);
    for (int c = 0; c < 3; ++c) SL_EXPECT(decoded.pixels.at(c) >= 253);
    GameShortcut entry{GameShortcut::prefix + 0x2000, {1, 2, "Mixed alpha"}, 256, IconBackground::White};
    shortcut::Package pkg;
    SL_EXPECT(shortcut::build_package(pkg, &entry, jpeg, [](void*, unsigned char*) {}, nullptr));
    SL_EXPECT(std::equal(jpeg.begin(), jpeg.end(), pkg.content[1].begin() + 0x18e00));
}

SL_TEST("HOME: pastel surround beats a saturated interior, transparent RGB is ignored") {
    DecodedCoverRGBA img{400, 260, Bytes(400*260*4)};
    for (int y=0; y<260; ++y) for (int x=0; x<400; ++x) {
        auto* p = img.pixels.data()+4*(y*400+x);
        const bool logo = x >= 100 && x<300 && y>=80 && y<180;
        const bool visible = x >= 20 && x<380 && y>=10 && y<250;
        p[0] = logo ? 118 : 254;
        p[1] = 210;
        p[2] = logo ? 246 : 234;
        p[3] = visible ? 255 : 0;
        if (!visible) { p[0] = 0; p[1] = 254; p[2] = 0; }
    }
    const auto palette = game_icon::analyze(img);
    SL_EXPECT_EQ(palette.count, 2);
    SL_EXPECT_EQ(shortcut::hex(palette.colors[0]), "#FED2EA");
    SL_EXPECT_EQ(shortcut::hex(palette.colors[1]), "#76D2F6");
    const auto preview = game_icon::render({img,"test",400,260}, Bytes(64*64*4), IconBackground::Accent);
    SL_EXPECT(preview.jpeg.empty()); // Rendering needs a square source.
}

SL_TEST("HOME: interior highlights remain selectable, red wraps, muted icons have a fallback") {
    DecodedCoverRGBA img{100, 100, Bytes(100*100*4,255)};
    auto fill = [&](int start, int end, unsigned rgb) {
        for (int i=start; i<end; ++i) {
            auto* p = img.pixels.data()+4*i;
            p[0] = rgb>>16; p[1] = rgb>>8; p[2] = rgb;
        }
    };
    fill(0,10000,0x888888);
    fill(0,600,0xfbb947);
    // Same 2900 pastel pixels, first touching both edges, then fully inside.
    fill(3000,5900,0xfed8b4);
    SL_EXPECT_EQ(shortcut::hex(game_icon::accent(img)), "#FED8B4");
    fill(3000,5900,0x888888);
    for (int y=20; y<78; ++y) fill(y*100+25,y*100+75,0xfed8b4);
    const auto palette = game_icon::analyze(img);
    SL_EXPECT_EQ(palette.count,3);
    SL_EXPECT_EQ(shortcut::hex(palette.colors[0]), "#FBB947");
    SL_EXPECT_EQ(shortcut::hex(palette.colors[2]), "#FED8B4");
    auto preview = game_icon::render({img,"test",100,100}, Bytes(64*64*4), IconBackground::Accent);
    SL_EXPECT(!preview.jpeg.empty() && preview.color == palette.colors[0]);
    fill(0,5000,0xff0102);
    fill(5000,10000,0xff0201);
    SL_EXPECT_EQ(game_icon::analyze(img).count,1);
    fill(0,10000,0xffffff);
    SL_EXPECT(game_icon::accent(img) == IconBackground::Original);
    fill(0,10000,0);
    SL_EXPECT(game_icon::accent(img) == IconBackground::White);
    img.pixels.assign(img.pixels.size(),0);
    SL_EXPECT(game_icon::accent(img) == IconBackground::White);
}

SL_TEST("HOME: validate Unicode titles by scalar count and strictly parse HEX") {
    SL_EXPECT(shortcut::valid_title("Я"));
    SL_EXPECT(shortcut::valid_title("Doki Doki Literature Club Plus!"));
    SL_EXPECT(shortcut::valid_title("STEINS;GATE™ — 日本語 2"));
    std::string text;
    for (int i=0;i<35;++i) text += "遊";
    SL_EXPECT(shortcut::valid_title(text));
    SL_EXPECT(!shortcut::valid_title(text+"Я"));
    SL_EXPECT_EQ(shortcut::default_title({12,1,text+"Я"}),text);
    for (auto* bad : {"", " ", "...", "A\nB","a|b","abc\xE2\x80\xAE","\xc0\x80","\xed\xa0\x80","X\xf4\x90\x80\x80","Game "})
        SL_EXPECT(!shortcut::valid_title(bad));
    SL_EXPECT(!shortcut::valid_title(std::string("a\0b",3)));
    SL_EXPECT_EQ(shortcut::default_title({9,1,"\n"}),"Steam 9");
    SL_EXPECT_EQ(shortcut::hex(shortcut::parse_hex("#03aC0f").value()),"#03AC0F");
    SL_EXPECT(shortcut::parse_hex("000000") == IconBackground::Black);
    for (auto* bad : {"fff","##123456","#12345z","12345678","#00-FFF"," 000000"})
        SL_EXPECT(!shortcut::parse_hex(bad));
}

SL_TEST("HOME: keep badge visibility, RGB, file path and per-PC title, migrate old colors") {
    const auto path = "build-switch/host-tests/shortcut-editor.ini";
    AppConfig c;
    c.game_shortcuts = {
        {GameShortcut::prefix, {1,2,"Name 1"}, 256, IconBackground(0xfbb947), "sdmc:/Art/Своя 1.PNG", false},
        {GameShortcut::prefix+0x2000, {1,3,"Name 2"}, 32, IconBackground::Accent},
        {GameShortcut::prefix+0x4000, {1,4,"Name 3"}, 64}
    };
    SL_EXPECT(c.save(path));
    std::ofstream(path,std::ios::app) << "game_shortcut_bg=" << GameShortcut::prefix+0x4000 << " 2\n";
    AppConfig loaded;
    SL_EXPECT(loaded.load(path));
    const auto& saved = loaded.game_shortcuts.at(0);
    SL_EXPECT(saved.background == IconBackground(0xfbb947) && !saved.can_upgrade());
    SL_EXPECT_EQ(saved.icon_file,c.game_shortcuts[0].icon_file);
    SL_EXPECT_EQ(saved.game.title,"Name 1");
    SL_EXPECT(!saved.show_badge);
    SL_EXPECT(loaded.game_shortcuts.at(1).show_badge);
    SL_EXPECT(loaded.game_shortcuts.at(2).show_badge);
    SL_EXPECT(loaded.game_shortcuts.at(1).background == IconBackground::Accent);
    SL_EXPECT(loaded.game_shortcuts.at(2).background == IconBackground::Black);
    std::filesystem::remove(path);
}

SL_TEST("HOME: changing only the shortcut name updates control data and keeps the program") {
    GameShortcut entry{GameShortcut::prefix,{77,88,"Original name"}, 256};
    auto identity = [](void*, unsigned char*) {};
    const auto jpeg = read_icon("build-switch/icon_256.jpg");
    shortcut::Package before, after;
    SL_EXPECT(shortcut::build_package(before, &entry, jpeg, identity, nullptr));
    entry.game.title = "Другое имя";
    SL_EXPECT(shortcut::build_package(after, &entry, jpeg, identity, nullptr));
    SL_EXPECT(before.content[0] == after.content[0]);
    SL_EXPECT(std::memcmp(before.database+72, after.hashes[1], 16) != 0);
    SL_EXPECT(std::memcmp(after.database+72, after.hashes[1], 16) == 0);
    entry.game.title = "bad\nname";
    SL_EXPECT(!shortcut::build_package(after, &entry, jpeg, identity, nullptr));
}

SL_TEST("HOME: SD image loading keeps the aspect ratio, fills transparent padding and rejects bad input") {
    namespace fs = std::filesystem;
    for (auto* bad : {"romfs:/a.png", "sdmc:/../a.PNG","sdmc:/a.txt","sdmc:/a\nb.jpg"})
        SL_EXPECT(!shortcut::image_path(bad));
    SL_EXPECT(shortcut::image_path("sdmc:/Game.ico"));
    struct Restore {
        fs::path root = fs::current_path();
        ~Restore() { fs::current_path(root); }
    } restore;
    fs::current_path("build-switch/host-tests");
    fs::create_directories("sdmc:/Art");
    const auto copy = [&](const std::string& src, const std::string& file) {
        fs::copy_file(restore.root/src, file, fs::copy_options::overwrite_existing);
        auto result = game_icon::load_file(file);
        fs::remove(file);
        return result;
    };
    auto icon = copy("assets/ico_512x512.png","sdmc:/Art/Game 1.PNG");
    SL_EXPECT_EQ(icon.width,512);
    auto photo = copy("assets/bg_1920x1080.jpg","sdmc:/Art/Wallpaper.jpeg");
    SL_EXPECT_EQ(photo.width,1920);
    SL_EXPECT_EQ(photo.height,1080);
    SL_EXPECT_EQ(photo.image.width,512);
    SL_EXPECT_EQ(photo.image.height,512);
    SL_EXPECT_EQ(photo.image.pixels.at(3),0);
    SL_EXPECT_EQ(photo.image.pixels.at(512*112*4+3),255);
    SL_EXPECT(!copy("README.md","sdmc:/Art/broken.jpg").image.width);
}

SL_TEST("HOME: badge edges are filtered before the final reduction") {
    DecodedCoverRGBA img{32,32,Bytes(32*32*4,255)};
    Bytes mark(64*64*4);
    for (int y=0;y<64;++y) for (int x=32;x<64;++x) mark[(y*64+x)*4+3] = 255;
    auto jpeg = game_icon::decode(game_icon::compose(img,mark));
    const auto at = [&](int x) { return jpeg.pixels.at((232*256+x)*4); };
    SL_EXPECT(at(230)>248 && at(233)<237 && at(233)>180);
    SL_EXPECT(at(234)>18 && at(234)<76 && at(237)<7);
}
