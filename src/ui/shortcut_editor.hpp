#pragma once
#include "core/game_icon.hpp"
#include <atomic>
#include <pthread.h>

namespace switchlink {
class AppUI;
struct DekoTexture;

class ShortcutEditor {
public:
    explicit ShortcutEditor(AppUI& app) : ui(app) {}
    bool active() const { return open_; }
    void open();
    void shutdown();
    void tick();
    void draw();
    void button(int button);
    void move(int dx, int dy);
    void touch(int x, int y);

private:
    void close();
    void load(std::string file);
    void apply_source(game_icon::Source source, const game_icon::Palette& palette);
    void compose();
    void edit_text(bool hex);
    void choose();
    void review();
    void tab(int page);
    void browse(const std::string& directory);
    void draw_browser();
    void draw_confirmation();
    IconBackground selected_color() const;
    std::string source_label() const;

    AppUI& ui;
    bool open_ = false, confirming_ = false, browsing_ = false;
    bool show_badge_ = true;
    int page_ = 0;
    std::array<int,3> focus_{};
    int selection_ = 0;
    IconBackground custom_ = IconBackground::White;
    game_icon::Palette suggested_;
    RecentGame game_;
    std::string file_;
    struct Item { std::string name; bool folder; };
    std::vector<Item> files_;
    std::string directory_;
    int cursor_ = 0;
    game_icon::Source source_;
    game_icon::Source cached_steam_;
    game_icon::Palette cached_palette_;
    game_icon::Art preview_;
    DekoTexture* texture_ = nullptr;

    // All disk and network image reads run on one cancellable worker. A new
    // selection supersedes any in-flight read without blocking the user interface.
    struct Load {
        RecentGame game;
        std::string file;
        game_icon::Source source;
        game_icon::Palette suggested;
        pthread_t thread{};
        std::atomic<bool> cancel{false}, done{false};
    } job_;
    bool running_ = false, pending_ = false;
};
} // namespace switchlink
