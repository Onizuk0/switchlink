#pragma once
#include "core/shortcut_installer.hpp"
#include "core/game_icon.hpp"
#include "core/logger.hpp"
#include <atomic>
#include <deque>
#include <pthread.h>

namespace switchlink {

// The UI owns the registry. A single worker operates on a snapshot, never on AppConfig.
class GameShortcuts {
public:
    void init(const AppConfig& config, uint64_t running);
    struct Request {
        RecentGame game;
        IconBackground background = IconBackground::Accent;
        std::string file{};
        game_icon::Art preview{};
        bool show_badge = true;
    };
    const char* request(AppConfig& config, Request request);
    std::span<const uint8_t> badge(bool enabled) const {
        return enabled ? std::span<const uint8_t>(badge_) : std::span<const uint8_t>{};
    }
    void after_stream(const AppConfig& config);
    const char* tick(AppConfig& config, Logger& logger, bool allow_refresh);
    void stop(AppConfig& config, Logger& logger);
private:
    bool start(const GameShortcut& entry, bool manual, bool refresh, bool repaint = false, game_icon::Art preview = {});
    const char* finish(AppConfig& config, Logger& logger);
    std::vector<uint8_t> badge_;
    std::deque<uint64_t> retry_;
    game_icon::Art preview_;
    std::deque<Request> pending_;
    GameShortcut entry_;
    bool manual_ = false, refresh_ = false, repaint_ = false, active_ = false;
    pthread_t worker_{};
    std::atomic<bool> done_{false}, cancel_{false};
    ShortcutResult result_ = ShortcutResult::Failed;
    bool generated_image_ = false;
    std::string art_detail_;
    std::string detail_;
};
} // namespace switchlink
