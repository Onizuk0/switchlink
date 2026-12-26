#include "core/game_shortcuts.hpp"
#include "core/shortcut_options.hpp"
#include "core/platform.hpp"

#include <algorithm>
#include <fstream>

namespace switchlink {
void GameShortcuts::init(const AppConfig& config, uint64_t running) {
    std::ifstream badge("romfs:/shortcut_badge.rgba", std::ios::binary);
    uint32_t dims[2]{};
    badge.read(reinterpret_cast<char*>(dims), sizeof(dims));
    if (dims[0] == 64 && dims[1] == 64) {
        badge_.resize(64 * 64 * 4);
        if (!badge.read(reinterpret_cast<char*>(badge_.data()), badge_.size())) badge_.clear();
    }
    for (const auto& entry : config.game_shortcuts) {
        if (!entry.can_upgrade()) continue;
        if (entry.program_id == running) retry_.push_front(entry.program_id);
        else retry_.push_back(entry.program_id);
    }
}

bool GameShortcuts::start(const GameShortcut& entry, bool manual, bool refresh, bool repaint, game_icon::Art preview) {
    entry_ = entry;
    entry_.background = entry.background.value_or(IconBackground::Accent);
    entry_.game.title = shortcut::default_title(entry.game);
    preview_ = std::move(preview);
    repaint_ = repaint;
    manual_ = manual;
    refresh_ = refresh;
    done_ = false;
    cancel_ = false;
    result_ = ShortcutResult::Failed;
    detail_.clear();
    art_detail_.clear();
    generated_image_ = false;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, 512 * 1024);
    active_ = pthread_create(&worker_, &attr, [](void* context) -> void* {
        auto& job = *static_cast<GameShortcuts*>(context);
        auto& target = job.entry_;
        // An editor confirmation owns the exact JPEG that the user saw.
        auto art = std::move(job.preview_);
        if (art.jpeg.empty() && target.icon_file.empty())
            art = game_icon::fetch(target.game, target.icon_size, job.badge(target.show_badge), job.cancel_,
                                   *target.background, job.manual_ && job.refresh_);
        const auto bg = icon_background_rgb(art.color);
        job.generated_image_ = !art.jpeg.empty();
        job.art_detail_ = " background=" + std::to_string(bg[0]) + "," + std::to_string(bg[1]) + "," +
            std::to_string(bg[2]) + " source=" + art.source + " transparent=" +
            std::to_string(art.transparent_pixels) + " partialAlpha=" +
            std::to_string(art.partial_alpha_pixels) + " jpegBytes=" + std::to_string(art.jpeg.size());
        if (!job.cancel_) {
            if (job.repaint_ && !art.native_size) {
                job.result_ = ShortcutResult::IconUnavailable;
            } else if (job.refresh_ && !art.native_size && !job.repaint_) {
                job.result_ = job.manual_ ? ShortcutInstaller::refresh_icon_cache(target.program_id, job.detail_)
                                          : ShortcutResult::AlreadyExists;
            } else {
                target.icon_size = art.native_size;
                job.result_ = ShortcutInstaller::install_game(target, art.jpeg, job.refresh_, job.detail_);
            }
        }
        job.done_ = true;
        return nullptr;
    }, this) == 0;
    pthread_attr_destroy(&attr);
    return active_;
}

const char* GameShortcuts::request(AppConfig& config, Request req) {
    auto& game = req.game;
    if (!game.host_client_id && config.selected_host()) game.host_client_id = config.selected_host()->client_id;
    if (!game.host_client_id || !config.find_saved_host({}, game.host_client_id)) return "shortcut_no_host";
    if (!shortcut::valid_title(game.title)) return "shortcut_title_error";
    if (!req.file.empty() && (!shortcut::image_path(req.file) || req.preview.jpeg.empty()))
        return "shortcut_file_error";
    if (active_) {
        const auto same_game = [&](const RecentGame& other) {
            return other.game_id == game.game_id && other.host_client_id == game.host_client_id;
        };
        std::erase_if(pending_, [&](const Request& item) { return same_game(item.game); });
        if (!manual_ || !same_game(entry_.game) || entry_.background != req.background ||
            entry_.game.title != game.title || entry_.icon_file != req.file ||
            entry_.show_badge != req.show_badge || !req.preview.jpeg.empty())
            pending_.push_back(std::move(req));
        return "shortcut_busy";
    }
    const auto* existing = config.shortcut_for(game.host_client_id, game.game_id);
    const auto id = existing ? existing->program_id : ShortcutInstaller::free_id(config, game);
    if (!id) return "shortcut_failed";
    const bool refresh = existing && ShortcutInstaller::is_installed(id);
    const bool repaint = refresh && (existing->background != req.background ||
        existing->game.title != game.title || existing->icon_file != req.file || existing->show_badge != req.show_badge);
    // The quick action may deliberately switch from a large custom file back
    // to a smaller Steam icon. Keep the installed shortcut if Steam has none.
    const int prior_size = refresh && existing->icon_file.empty() ? existing->icon_size : 0;
    GameShortcut entry{id, game, prior_size, req.background, req.file, req.show_badge};
    if (!existing) {
        // Persist routing before publishing the icon, even if HOME closes us immediately.
        config.game_shortcuts.push_back(entry);
        if (!config.save(Platform::config_path())) {
            config.game_shortcuts.pop_back();
            return "shortcut_failed";
        }
    }
    std::erase(retry_, id);
    return start(entry, true, refresh, repaint, std::move(req.preview)) ? "shortcut_busy" : "shortcut_failed";
}

const char* GameShortcuts::finish(AppConfig& config, Logger& logger) {
    pthread_join(worker_, nullptr);
    active_ = false;
    const auto message = ": gameId=" + std::to_string(entry_.game.game_id) +
        " programId=" + std::to_string(entry_.program_id) +
        " iconSource=" + (entry_.icon_size ? std::to_string(entry_.icon_size) : "SwitchLink") +
        art_detail_ + " " + detail_;
    if (result_ == ShortcutResult::Added || (result_ == ShortcutResult::AlreadyExists && generated_image_)) {
        for (auto& item : config.game_shortcuts) {
            if (item.program_id != entry_.program_id) continue;
            item = entry_;
            if (!config.save(Platform::config_path())) logger.warn("Could not save shortcut icon settings");
            break;
        }
    }
    if (result_ == ShortcutResult::Added || result_ == ShortcutResult::AlreadyExists) {
        if (result_ == ShortcutResult::Added || manual_) {
            const char* action = result_ == ShortcutResult::AlreadyExists ? "HOME shortcut unchanged" :
                                 refresh_ ? "HOME shortcut updated" : "HOME shortcut installed";
            logger.info(std::string(action) + message);
            if (manual_) logger.flush();
        }
        return manual_ ? (result_ == ShortcutResult::Added ? "game_shortcut_added" : "game_shortcut_exists") : nullptr;
    }
    if (!cancel_) logger.warn("HOME shortcut installation failed" + message);
    if (result_ == ShortcutResult::IconUnavailable) return "icon_unavailable";
    return manual_ ? "shortcut_failed" : nullptr;
}

void GameShortcuts::after_stream(const AppConfig& config) {
    for (const auto& item : config.game_shortcuts) {
        if (item.can_upgrade() && item.game.host_client_id == config.selected_host_id &&
            game_icon::has_better_stream_icon(item) &&
            std::find(retry_.begin(), retry_.end(), item.program_id) == retry_.end())
            retry_.push_back(item.program_id);
    }
}

const char* GameShortcuts::tick(AppConfig& config, Logger& logger, bool allow_refresh) {
    if (active_) return done_ ? finish(config, logger) : nullptr;
    if (!pending_.empty()) {
        auto next = std::move(pending_.front());
        pending_.pop_front();
        return request(config, std::move(next));
    }
    if (!allow_refresh || retry_.empty()) return nullptr;
    const auto id = retry_.front();
    retry_.pop_front();
    const auto* item = config.shortcut_by_id(id);
    if (item && item->can_upgrade() && config.find_saved_host({}, item->game.host_client_id) && ShortcutInstaller::is_installed(id))
        start(*item, false, true);
    return nullptr;
}

void GameShortcuts::stop(AppConfig& config, Logger& logger) {
    if (!active_) return;
    cancel_ = true;
    finish(config, logger);
}
} // namespace switchlink
