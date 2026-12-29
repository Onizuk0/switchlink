#include "test_framework.hpp"
#include "core/release_updater.hpp"
#include "ui/settings_layout.hpp"

#include <algorithm>
#include <set>

using namespace switchlink;
using namespace switchlink::updater_detail;

SL_TEST("Releases: compare numbers before channel and round-trip the displayed version") {
    Version previous{};
    for (const auto* label : {"v1.6.9", "v1.7.0-alpha", "v1.7.0-beta", "v1.7.0", "v1.7.1-alpha",
                               "v1.9.9", "v1.10.0-alpha", "v2.0.0"}) {
        Version current;
        SL_EXPECT(parse_version(label, current));
        SL_EXPECT_EQ(current.label(), label);
        SL_EXPECT(current > previous);
        previous = current;
    }
    Version old;
    SL_EXPECT(parse_version("1.6.1", old));
    SL_EXPECT_EQ(old.label(), "v1.6.1");
}

SL_TEST("Releases: no ambiguous suffix or path is allowed in a download tag") {
    Version version{};
    for (auto text : {"", "v", "v1.-1.0", "v1.7.0-", "v1.7.0-rc", "v1.7.0-beta.1", "v1.7.0-alpha/",
                      "v1.7.0-alpha?x", "v1.7.0%20beta", "v1.7.0/../foo", "v1.7.0-beta ", "1.7.0+debug"})
        SL_EXPECT(!parse_version(text, version));
}

SL_TEST("Releases: newest usable upload wins independently of order, drafts and nested text") {
    const auto best = ReleaseList(R"([
        {"tag_name":"v2.0.0","draft":true,"assets":[{"name":"switchlink.nro","state":"uploaded"}]},
        {"tag_name":"v1.8.0","draft":false,"assets":[{"name":"switchlink.nro","state":"starter"}]},
        {"tag_name":"v1.9.0","draft":false,"assets":[{"name":"other.nro","state":"uploaded"}]},
        {"assets":[{"state":"uploaded","name":"switchlink.nro"}],"tag_name":"v1.7.0-beta",
         "body":"\"tag_name\":\"v9.9.9\" }],[","draft":false,"prerelease":true},
        {"draft":false,"tag_name":"v1.7.0-alpha","assets":[{"state":"uploaded","name":"switchlink.nro"}]},
        {"draft":false,"tag_name":"v1.6.1","author":{"tag_name":"v7.0.0","id":123},"name":null,
         "assets":[{"name":"switchlink.nro","state":"uploaded"}]}
    ])").latest();
    SL_EXPECT(best && best->needs_confirmation());
    SL_EXPECT_EQ(best->tag, "v1.7.0-beta");
    SL_EXPECT(best->version.channel == Channel::Beta);
}

SL_TEST("Releases: alpha and beta require approval even if GitHub's prerelease flag is false") {
    for (auto suffix : {"-alpha", "-beta", ""}) {
        const std::string tag = std::string("v1.7.0") + suffix;
        const std::string json = R"([{"tag_name":")" + tag + R"(","prerelease":false,"draft":false,
            "assets":[{"name":"switchlink.nro","state":"uploaded"}]}])";
        const auto release = ReleaseList(json).latest();
        SL_EXPECT(release && release->needs_confirmation() == (*suffix != 0));
        SL_EXPECT_EQ(release->version.label(), tag);
    }
}

SL_TEST("Releases: stable supersedes beta, unknown prereleases are never installed silently") {
    const auto best = ReleaseList(R"([
        {"tag_name":"v1.7.0-beta","draft":false,"assets":[{"name":"switchlink.nro","state":"uploaded"}]},
        {"tag_name":"v1.7.0","draft":false,"assets":[{"name":"switchlink.nro","state":"uploaded"}]},
        {"tag_name":"v1.8.0","draft":false,"prerelease":true,"assets":[{"name":"switchlink.nro","state":"uploaded"}]}
    ])").latest();
    SL_EXPECT(best && !best->needs_confirmation());
    SL_EXPECT_EQ(best->tag, "v1.7.0");
    const auto named = ReleaseList(R"([{"name":"SwitchLink v1.8.0-alpha","tag_name":"v1.8.0",
        "draft":false,"prerelease":true,"assets":[{"name":"switchlink.nro","state":"uploaded"}]}])").latest();
    SL_EXPECT(named && named->needs_confirmation());
    SL_EXPECT_EQ(named->version.label(), "v1.8.0-alpha");
}

SL_TEST("Releases: reject truncated lists, error responses and unusable assets") {
    SL_EXPECT(!ReleaseList(R"({"message":"rate limit"})").latest());
    SL_EXPECT(!ReleaseList(R"([{"tag_name":"v1.7.0","draft":false,"assets":[]}])").latest());
    SL_EXPECT(!ReleaseList(R"([{"tag_name":"v1.7.0","draft":false,"assets":[{"name":"switchlink.nro","state":"uploaded"}]})").latest());
    SL_EXPECT(!ReleaseList(R"([{"tag_name":"v1.7.0","draft":false,"assets":[{"uploader":{"name":"switchlink.nro"},"state":"uploaded"}]}])").latest());
}

SL_TEST("Settings: About is reachable from either side, Bridge returns to its network row") {
    const auto root = settings::tiles(SettingsTab::Root);
    SL_EXPECT(root.back().action == SettingsTab::About);
    SL_EXPECT_EQ(settings::move_tile(SettingsTab::Root, 0, -1, 0), 3);
    SL_EXPECT_EQ(settings::move_tile(SettingsTab::Root, 3, 1, 0), 0);
    SL_EXPECT_EQ(settings::parent(SettingsTab::About, false).focus, 3);
    const auto parent = settings::parent(SettingsTab::Bridge, false);
    SL_EXPECT(parent.page == SettingsTab::Network && parent.focus == settings::kBridgeRow);
    SL_EXPECT(settings::parent(SettingsTab::BridgePair, false).page == SettingsTab::Bridge);
    for (auto page : {SettingsTab::Root, SettingsTab::App, SettingsTab::Game}) {
        std::set<std::string_view> icons;
        for (const auto& tile : settings::tiles(page)) SL_EXPECT(icons.insert(tile.icon).second);
    }
}

SL_TEST("Bridge settings: browse only eligible PCs, keeping Steam selection and other links intact") {
    AppConfig cfg;
    cfg.saved_hosts = {{"A", "10.0.0.1", 1, true}, {"B", "10.0.0.2", 2, true},
                       {"C", "10.0.0.3", 3, true}, {"D", "10.0.0.4", 4, false},
                       {"E", "10.0.0.5", 5, true, false, {}, 27047}, {"F", "10.0.0.6", 6, true}};
    cfg.forgotten_host_ids.insert(6);
    cfg.select_host(cfg.saved_hosts.front());
    Routes routes;
    auto select = [&](bool pairing, uint64_t id, int step = 0) {
        return settings::bridge_selection(cfg, routes, pairing, id, step);
    };
    SL_EXPECT(!select(false, 1).host);
    SL_EXPECT_EQ(select(true, 1).count, 3);
    routes.link(1, true);
    routes.link(2, true);
    SL_EXPECT_EQ(select(true, 1).host->client_id, 3u);
    SL_EXPECT_EQ(select(false, 1, -1).host->client_id, 2u);
    std::reverse(cfg.saved_hosts.begin(), cfg.saved_hosts.end());
    SL_EXPECT_EQ(select(false, 2).host->client_id, 2u);
    routes.link(2, false);
    SL_EXPECT_EQ(select(false, 2).host->client_id, 1u);
    SL_EXPECT_EQ(select(true, 2).host->client_id, 2u);
    SL_EXPECT(cfg.selected_host_id == 1 && routes.get(1).linked);
}

SL_TEST("Releases: declining a preview clears the offer, approval is bound to one tag") {
    ReleaseOffer offer;
    const Release alpha{{1, 7, 0, Channel::Alpha}, "v1.7.0-alpha"};
    const Release beta{{1, 7, 0, Channel::Beta}, "v1.7.0-beta"};
    const Release stable{{1, 7, 0}, "v1.7.0"};
    SL_EXPECT(offer.consider({1, 6, 1}, alpha) == UpdateStatus::AwaitingConfirmation);
    SL_EXPECT_EQ(offer.label(), alpha.tag);
    SL_EXPECT(!offer.respond(false));
    SL_EXPECT(offer.label().empty() && !offer.respond(true));
    SL_EXPECT(offer.consider(alpha.version, beta) == UpdateStatus::AwaitingConfirmation);
    const auto approved = offer.respond(true);
    SL_EXPECT(approved && approved->tag == beta.tag);
    SL_EXPECT(!offer.respond(true));
    SL_EXPECT(offer.consider(beta.version, stable) == UpdateStatus::Downloading);
    SL_EXPECT(offer.consider(stable.version, stable) == UpdateStatus::Current);
    SL_EXPECT(offer.consider(stable.version, alpha) == UpdateStatus::Current);
}

SL_TEST("Releases: NACP must match the exact channel, including on a same-number upgrade") {
    constexpr size_t aset = 0x80, nacp = aset + 0x38;
    std::string bytes(nacp + 0x4000, '\0');
    bytes.replace(0x10, 4, "NRO0");
    bytes[0x18] = static_cast<char>(aset);
    bytes.replace(aset, 4, "ASET");
    for (size_t field : {8, 24, 40}) bytes[aset + field] = 0x38;
    bytes[aset + 33] = 0x40;
    bytes.replace(nacp, 10, "SwitchLink");
    for (auto channel : {Channel::Alpha, Channel::Beta, Channel::Stable}) {
        const Version version{1, 7, 0, channel};
        auto field = version.label();
        field.resize(16, '\0');
        bytes.replace(nacp + 0x3060, 16, field);
        for (auto expected : {Channel::Alpha, Channel::Beta, Channel::Stable}) {
            std::istringstream stream(bytes);
            stream.seekg(0, std::ios::end);
            SL_EXPECT(matches_release(stream, bytes.size(), {1, 7, 0, expected}) == (channel == expected));
        }
    }
}
