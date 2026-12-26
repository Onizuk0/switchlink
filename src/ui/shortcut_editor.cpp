#include "ui/shortcut_editor.hpp"
#include "ui/app_ui.hpp"
#include "ui/theme.hpp"
#include "core/platform.hpp"
#include "core/shortcut_options.hpp"

#include <algorithm>
#include <filesystem>
#include <utility>

namespace switchlink {
using namespace theme;
namespace {
constexpr const char* tabs[] = {"shortcut_icon", "shortcut_name", "shortcut_bg"};
constexpr IconBackground presets[] = {
    IconBackground::White, IconBackground(0x858b95), IconBackground::Original, IconBackground::Black,
    IconBackground(0xe54b4b), IconBackground(0xff8a35), IconBackground(0xffd447), IconBackground(0x36bd75),
    IconBackground(0x18bec4), IconBackground(0x337af0), IconBackground(0x9254e8), IconBackground(0xf05a9d)
};
constexpr int columns = game_icon::Palette::capacity;
constexpr int hex_index = columns + std::size(presets);
constexpr int rows = 7;
constexpr SDL_Rect tab_rect(int i) { return {226 + i*280, 68, 268, 54}; }
constexpr int badge_index = 2;
constexpr int choice_count(int page) { return page == 0 ? 3 : page == 1 ? 2 : hex_index+1; }
constexpr SDL_Rect choice_rect(int i) { return {548, 239+i*108, 624, i == badge_index ? 64 : 88}; }
constexpr SDL_Rect color_rect(int i) {
    if (i == hex_index) return {548, 498, 624, 62};
    if (i < columns) return {548+i*106, 205, 94, 78};
    return {548+(i%columns)*106, 335+(i/columns-1)*76, 94, 66};
}
constexpr SDL_Rect file_rect(int i) { return {88, 133+i*63, 1104, 56}; }
constexpr SDL_Rect prev_page{88, 583, 116, 54}, next_page{1076, 583, 116, 54};
static_assert(file_rect(rows-1).y + file_rect(rows-1).h + 6 < std::min(prev_page.y, next_page.y),
              "Keep the final file row and its shadow above the page buttons");
constexpr SDL_Rect confirm_button{660, 490, 356, 60}, cancel_button{264, 490, 356, 60};
constexpr SDL_Rect review_button{1040, 652, 208, 68};
constexpr SDL_Rect back_button{32, 652, 238, 68};
bool inside(int x, int y, SDL_Rect r) {
    return x >= r.x && y >= r.y && x < r.x+r.w && y < r.y+r.h;
}

std::string fit(TTF_Font* font, const std::string& value, int width) {
    int w = 0;
    if (TTF_SizeUTF8(font, value.c_str(), &w, nullptr) == 0 && w <= width) return value;
    std::string out;
    for (size_t i = 0; i < value.size();) {
        size_t end = i + 1;
        while (end < value.size() && (uint8_t(value[end]) & 0xc0) == 0x80) ++end;
        auto candidate = value.substr(0, end);
        if (TTF_SizeUTF8(font, candidate.c_str(), &w, nullptr) != 0 || w > width-24) break;
        out = std::move(candidate);
        i = end;
    }
    return out + "…";
}

SDL_Color swatch(IconBackground color) {
    auto rgb = icon_background_rgb(color);
    return {rgb[0], rgb[1], rgb[2], 255};
}
} // namespace

void ShortcutEditor::open() {
    game_ = ui.settings_game_;
    if (!game_.host_client_id && ui.config_.selected_host())
        game_.host_client_id = ui.config_.selected_host()->client_id;
    game_.title = shortcut::default_title(game_);
    open_ = true;
    browsing_ = confirming_ = false;
    page_ = selection_ = 0;
    focus_.fill(0);
    custom_ = IconBackground::White;
    show_badge_ = true;
    std::string file;
    if (const auto* saved = ui.settings_shortcut()) {
        game_.title = shortcut::default_title(saved->game);
        file = saved->icon_file;
        show_badge_ = saved->show_badge;
        const auto bg = saved->background.value_or(IconBackground::Accent);
        if (bg != IconBackground::Accent)
            selection_ = columns + int(std::find(std::begin(presets),std::end(presets),bg) - std::begin(presets));
        if (selection_ == hex_index) custom_ = bg;
        focus_[2] = selection_;
    }
    focus_[0] = file.empty() ? 0 : 1;
    ui.toast_until_ms_ = 0;
    ui.sounds_.play(UiSfx::Notify);
    load(std::move(file));
}

void ShortcutEditor::close() {
    open_ = pending_ = confirming_ = browsing_ = false;
    job_.cancel = true;
    files_.clear();
    source_ = {};
    cached_steam_ = {};
    preview_ = {};
    ui.deko_.destroy_texture(std::exchange(texture_, nullptr));
}

void ShortcutEditor::shutdown() {
    close();
    if (running_) {
        pthread_join(job_.thread, nullptr);
        running_ = false;
    }
}

void ShortcutEditor::load(std::string file) {
    if (file_.empty() && source_.image.width) {
        if (file.empty()) return;
        cached_steam_ = std::move(source_);
        cached_palette_ = suggested_;
    }
    file_ = std::move(file);
    source_ = {};
    preview_ = {};
    // Preserve an explicitly picked shade across artwork changes, even if it
    // is absent from the new palette. Only automatic mode follows the image.
    if (selection_ > 0 && selection_ < columns) {
        custom_ = selected_color();
        selection_ = hex_index;
    }
    suggested_ = {};
    if (focus_[2] < columns) focus_[2] = selection_;
    ui.deko_.destroy_texture(std::exchange(texture_, nullptr));
    job_.cancel = true;
    pending_ = !file_.empty() || !cached_steam_.image.width;
    if (!pending_) apply_source(std::exchange(cached_steam_, {}), cached_palette_);
}

void ShortcutEditor::apply_source(game_icon::Source source, const game_icon::Palette& palette) {
    source_ = std::move(source);
    suggested_ = palette;
    if (selection_ == hex_index) {
        for (int i=1; i<suggested_.count; ++i) {
            if (suggested_.colors[i] != custom_) continue;
            if (focus_[2] == selection_) focus_[2] = i;
            selection_ = i;
            break;
        }
    }
    compose();
}

void ShortcutEditor::tick() {
    if (running_ && job_.done) {
        pthread_join(job_.thread, nullptr);
        running_ = false;
        if (open_ && !job_.cancel) apply_source(std::move(job_.source), job_.suggested);
        job_.source = {};
    }
    if (!pending_ || running_) return;
    pending_ = false;
    job_.game = game_;
    job_.file = file_;
    job_.cancel = job_.done = false;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, 512*1024);
    running_ = pthread_create(&job_.thread, &attr, [](void* ptr) -> void* {
        auto& job = *static_cast<Load*>(ptr);
        job.source = job.file.empty() ? game_icon::best_source(job.game, job.cancel)
                                      : game_icon::load_file(job.file);
        if (!job.cancel) job.suggested = game_icon::analyze(job.source.image);
        job.done = true;
        return nullptr;
    }, &job_) == 0;
    pthread_attr_destroy(&attr);
    if (!running_) ui.show_toast("shortcut_file_error", 3200, true);
}

IconBackground ShortcutEditor::selected_color() const {
    if (!selection_) return IconBackground::Accent;
    if (selection_ < columns) return suggested_.colors[selection_];
    return selection_ == hex_index ? custom_ : presets[selection_-columns];
}

void ShortcutEditor::compose() {
    ui.deko_.destroy_texture(std::exchange(texture_, nullptr));
    preview_ = {};
    if (!source_.image.width) return;
    const auto color = selection_ == 0 ? suggested_.colors[0] : selected_color();
    preview_ = game_icon::render(source_, ui.shortcuts_.badge(show_badge_), color);
    const auto decoded = game_icon::decode(preview_.jpeg);
    if (decoded.width)
        texture_ = ui.deko_.create_rgba_texture(decoded.pixels.data(), decoded.width, decoded.height, decoded.width*4);
}

void ShortcutEditor::tab(int page) {
    page_ = (page + 3) % 3;
    ui.sounds_.play(UiSfx::Move);
}

void ShortcutEditor::move(int dx, int dy) {
    if (confirming_) return;
    if (browsing_) {
        if (files_.empty()) return;
        const int n = int(files_.size());
        cursor_ = dx ? std::clamp(cursor_ + rows*dx, 0, n-1) : (cursor_ + dy + n) % n;
    } else {
        auto& i = focus_[page_];
        if (page_ < 2) {
            const int count = choice_count(page_);
            i = (i + (dy ? dy : dx) + count) % count;
        } else if (i == hex_index) {
            if (dy) i = dy < 0 ? hex_index-columns : 0;
        } else if (dx) {
            const int width = i < columns ? suggested_.count : columns;
            i = i/columns*columns + (i%columns+dx+width)%width;
        }
        else {
            i += dy*columns;
            if (i < 0 || i >= hex_index) i = hex_index;
            else if (i < columns) i = std::min(i, suggested_.count-1);
        }
    }
    ui.sounds_.play(UiSfx::Move);
}

void ShortcutEditor::edit_text(bool is_hex) {
    SwkbdConfig keyboard{};
    if (R_FAILED(swkbdCreate(&keyboard, 0))) {
        ui.show_toast("shortcut_keyboard_error", 3200, true);
        return;
    }
    swkbdConfigMakePresetDefault(&keyboard);
    swkbdConfigSetType(&keyboard, is_hex ? SwkbdType_QWERTY : SwkbdType_Normal);
    swkbdConfigSetReturnButtonFlag(&keyboard, 0);
    swkbdConfigSetHeaderText(&keyboard, ui.i18n_.tr(is_hex ? "shortcut_hex" : "shortcut_name").c_str());
    swkbdConfigSetGuideText(&keyboard, is_hex ? "#RRGGBB" : ui.i18n_.tr("shortcut_name_hint").c_str());
    const auto initial = is_hex ? shortcut::hex(selection_ ? selected_color() : suggested_.colors[0]) : game_.title;
    swkbdConfigSetInitialText(&keyboard, initial.c_str());
    swkbdConfigSetStringLenMax(&keyboard, is_hex ? 7 : shortcut::title_limit);
    swkbdConfigSetStringLenMin(&keyboard, is_hex ? 6 : 1);
    char text[256]{};
    const Result rc = swkbdShow(&keyboard, text, sizeof(text));
    swkbdClose(&keyboard);
    if (R_FAILED(rc)) return;
    if (is_hex) {
        const auto color = shortcut::parse_hex(text);
        if (!color) { ui.show_toast("shortcut_hex_error", 3200, true); return; }
        custom_ = *color;
        selection_ = hex_index;
        compose();
    } else if (shortcut::valid_title(text)) game_.title = text;
    else ui.show_toast("shortcut_title_error", 3200, true);
}

void ShortcutEditor::browse(const std::string& directory) {
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::directory_iterator it(directory, ec), end;
    if (ec) { ui.show_toast("shortcut_dir_error", 3200, true); return; }
    std::vector<Item> items;
    if (directory != "sdmc:/") items.push_back({"..",true});
    for (; it != end; it.increment(ec)) {
        if (ec) break;
        const auto name = it->path().filename().string();
        if (name.empty() || name[0] == '.' || name.find(':') != name.npos) continue;
        const auto path = directory + name;
        if (path.size() > 768 || it->is_symlink(ec)) continue;
        if (it->is_directory(ec)) items.push_back({name,true});
        else if (shortcut::image_path(path) && it->is_regular_file(ec)) items.push_back({name,false});
    }
    if (ec) { ui.show_toast("shortcut_dir_error", 3200, true); return; }
    std::sort(items.begin(), items.end(), [](const auto& a, const auto& b) {
        return a.folder != b.folder ? a.folder : a.name < b.name;
    });
    directory_ = directory;
    files_ = std::move(items);
    cursor_ = 0;
    browsing_ = true;
}

void ShortcutEditor::choose() {
    if (confirming_) {
        if (!texture_ || preview_.jpeg.empty() || !shortcut::valid_title(game_.title)) return;
        const auto* notice = ui.shortcuts_.request(ui.config_, {game_, selected_color(), file_, preview_, show_badge_});
        ui.show_toast(notice, 3200, true);
        if (std::string_view(notice) == "shortcut_busy") close();
    } else if (browsing_) {
        if (files_.empty()) return;
        const auto item = files_[cursor_];
        if (item.name == "..") {
            const auto slash = directory_.rfind('/', directory_.size()-2);
            browse(directory_.substr(0, slash+1));
        } else if (item.folder) browse(directory_ + item.name + "/");
        else {
            browsing_ = false;
            load(directory_ + item.name);
        }
    } else if (page_ == 0) {
        if (focus_[0] == badge_index) {
            show_badge_ = !show_badge_;
            compose();
        } else if (!focus_[0]) load({});
        else {
            const auto folder = Platform::data_dir()+"/icons/";
            std::error_code ec;
            std::filesystem::create_directories(folder, ec);
            auto start = file_.empty() ? folder : file_.substr(0,file_.rfind('/')+1);
            if (!std::filesystem::is_directory(start, ec)) start = "sdmc:/";
            browse(start);
        }
    } else if (page_ == 1) {
        if (focus_[1] == 0) edit_text(false);
        else game_.title = shortcut::default_title(ui.settings_game_);
    } else if (focus_[2] == hex_index) edit_text(true);
    else { selection_ = focus_[2]; compose(); }
}

void ShortcutEditor::review() {
    if (browsing_ || confirming_) return;
    if (!texture_ || preview_.jpeg.empty()) {
        tab(0);
        ui.sounds_.play(UiSfx::Error);
        return;
    }
    if (!shortcut::valid_title(game_.title)) {
        tab(1);
        ui.show_toast("shortcut_title_error", 3200, true);
        return;
    }
    confirming_ = true;
    ui.sounds_.play(UiSfx::Notify);
}

void ShortcutEditor::button(int key) {
    if (key == SDL_CONTROLLER_BUTTON_B) {
        ui.sounds_.play(UiSfx::Back);
        if (confirming_) confirming_ = false;
        else if (browsing_) browsing_ = false;
        else close();
        return;
    }
    if (key == SDL_CONTROLLER_BUTTON_A) {
        ui.sounds_.play(UiSfx::Confirm);
        choose();
        return;
    }
    if (confirming_) return;
    switch (key) {
        case SDL_CONTROLLER_BUTTON_START: review(); break;
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: if (browsing_) move(-1,0); else tab(page_-1); break;
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: if (browsing_) move(1,0); else tab(page_+1); break;
        case SDL_CONTROLLER_BUTTON_DPAD_UP: move(0,-1); break;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN: move(0,1); break;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: move(-1,0); break;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: move(1,0); break;
        default: break;
    }
}

void ShortcutEditor::touch(int x, int y) {
    if (confirming_) {
        if (inside(x,y,cancel_button)) button(SDL_CONTROLLER_BUTTON_B);
        else if (inside(x,y,confirm_button)) button(SDL_CONTROLLER_BUTTON_A);
        return;
    }
    if (inside(x,y,back_button)) { button(SDL_CONTROLLER_BUTTON_B); return; }
    if (browsing_) {
        if (inside(x,y,prev_page)) move(-1,0);
        if (inside(x,y,next_page)) move(1,0);
        const int first = cursor_/rows*rows;
        for (int i=0; i<rows && first+i<int(files_.size()); ++i) {
            if (inside(x,y,file_rect(i))) { cursor_=first+i; button(SDL_CONTROLLER_BUTTON_A); return; }
        }
        return;
    }
    if (inside(x,y,review_button)) { review(); return; }
    for (int i=0; i<3; ++i) if (inside(x,y,tab_rect(i))) { tab(i); return; }
    for (int i=0; i<choice_count(page_); ++i) {
        if (page_ == 2 && i >= suggested_.count && i < columns) continue;
        if (!inside(x,y,page_ == 2 ? color_rect(i) : choice_rect(i))) continue;
        focus_[page_] = i;
        button(SDL_CONTROLLER_BUTTON_A);
        return;
    }
}

namespace {
void draw_title_lines(auto draw, TTF_Font* font, const std::string& text, int width, int cy) {
    auto lines = settings::wrap(text, width, [font](const std::string& s) {
        int w = 0;
        TTF_SizeUTF8(font, s.c_str(), &w, nullptr);
        return w;
    });
    int y = cy - (int(lines.size())-1)*13;
    for (const auto& line : lines) {
        draw(line, y);
        y += 26;
    }
}
} // namespace

std::string ShortcutEditor::source_label() const {
    const auto name = file_.empty() ? "Steam" : file_.substr(file_.rfind('/')+1);
    if (!source_.width) return name;
    return std::to_string(source_.width) + " × " + std::to_string(source_.height) + "  ·  " + name;
}

void ShortcutEditor::draw() {
    const auto& fg = ui.active_fonts();
    const auto& tr = ui.i18n_;
    ui.deko_.draw_rect(0,0,1280,720,7,12,24,160);
    if (browsing_) { draw_browser(); return; }
    if (confirming_) { draw_confirmation(); return; }
    ui.draw_text(fg.body, tr("shortcut_customize"), 640,33,kTextPrimary,true,true);
    ui.draw_icon("buttons","l",170,79,32,32);
    ui.draw_icon("buttons","r",1078,79,32,32);
    for (int i=0; i<3; ++i) {
        const auto rect = tab_rect(i);
        const bool active = page_ == i;
        ui.draw_rounded_card(rect, active ? kCardFocus : kPanelColor,
                             active ? kBorderFocus : kBorderNormal, 10, active ? 2 : 1);
        ui.draw_text(fg.body,tr(tabs[i]),rect.x+rect.w/2,95,active ? kTextPrimary : kTextMuted,true,true);
    }

    ui.draw_rounded_card({100,162,380,436}, kPanelColor,kBorderNormal,14,1);
    if (texture_) ui.deko_.draw_texture(texture_,162,194,256,256);
    else {
        const char* status = running_ || pending_ ? "update_downloading" :
            file_.empty() ? "shortcut_no_steam" : "shortcut_file_error";
        ui.draw_text_wrapped(fg.small,tr(status),118,289,344,24,kTextMuted,true);
    }
    draw_title_lines([&](const auto& line, int y) {
        ui.draw_text(fg.body,line,290,y,kTextPrimary,true,true);
    },fg.body,game_.title,348,504);
    ui.draw_text(fg.small,fit(fg.small,source_label(),342),290,566,kTextMuted,true,true);

    const int focus = focus_[page_];
    if (page_ < 2) {
        const bool icon = page_ == 0;
        ui.draw_text(fg.body, tr(tabs[page_]),548,194,kTextPrimary,false,true);
        const auto original = shortcut::default_title(ui.settings_game_);
        for (int i=0; i<choice_count(page_); ++i) {
            auto rect = choice_rect(i);
            const bool active = focus == i;
            ui.draw_rounded_card(rect,active ? kCardFocus : kCardColor,
                                 active ? kBorderFocus : kBorderNormal,10,active ? 3 : 1);
            if (i == badge_index) {
                const int cy = rect.y + rect.h/2;
                ui.draw_text(fg.body,tr("shortcut_badge"),rect.x+24,cy,kTextPrimary,false,true);
                ui.draw_text(fg.body,tr(show_badge_ ? "val_on" : "val_off"),rect.x+rect.w-68,cy,
                             show_badge_ ? kGoodGreen : kTextMuted,true,true);
                continue;
            }
            const auto& label = icon ? tr(i ? "shortcut_file" : "shortcut_steam")
                                     : tr(i ? "shortcut_reset" : "shortcut_edit");
            const auto value = icon ? (i ? (file_.empty() ? "PNG  ·  JPEG  ·  ICO" : file_.substr(file_.rfind('/')+1))
                                         : tr("shortcut_best"))
                                    : (i ? original : game_.title);
            ui.draw_text(fg.body,label,rect.x+24,rect.y+29,kTextPrimary,false,true);
            ui.draw_text(fg.small,fit(fg.small,value,544),rect.x+24,rect.y+59,kTextMuted,false,true);
            if (icon && (file_.empty() == (i == 0)))
                ui.draw_rounded_card({rect.x+580,rect.y+35,18,18},kGoodGreen,kGoodGreen,9,1);
        }
        ui.draw_text_wrapped(fg.small,tr(icon ? "shortcut_file_hint" : "shortcut_name_hint"),548,icon ? 539 : 465,624,24,kTextMuted);
        if (icon) ui.draw_text(fg.small,Platform::data_dir()+"/icons/",548,599,kTextMuted);
    } else {
        const auto color = selection_ ? selected_color() : suggested_.colors[0];
        ui.draw_text(fg.body,tr("shortcut_from_icon"),548,174,kTextPrimary,false,true);
        ui.draw_text(fg.small,tr("shortcut_presets"),548,309,kTextMuted,false,true);
        ui.draw_text(fg.body,shortcut::hex(color),1104,174,kTextPrimary,true,true);
        for (int i=0; i<=hex_index; ++i) {
            if (i >= suggested_.count && i < columns) continue;
            const auto r = color_rect(i);
            const bool active = focus == i;
            const auto fill = i == hex_index ? kCardColor : swatch(i < columns ? suggested_.colors[i] : presets[i-columns]);
            const auto ink = (fill.r*299 + fill.g*587 + fill.b*114 > 148000) ? kBgColor : kTextPrimary;
            ui.draw_rounded_card(r,active ? kCardFocus : kPanelColor,active ? kBorderFocus : kBorderNormal,
                                 10,active ? 3 : 1);
            ui.draw_rounded_card({r.x+6,r.y+6,r.w-12,r.h-12},fill,fill,6,1);
            if (i == hex_index)
                ui.draw_text(fg.small,tr("shortcut_hex"),r.x+r.w/2,r.y+r.h/2,ink,true,true);
            if (selection_ == i)
                ui.draw_rounded_card({r.x+r.w-26,r.y+13,13,13},ink,ink,6,1);
        }
        if (texture_ && !preview_.transparent_pixels && !preview_.partial_alpha_pixels)
            ui.draw_text_wrapped(fg.small,tr("shortcut_opaque"),548,577,624,22,kWarnYellow);
    }
    ui.draw_footer({{"b",tr("act_back")}}, {{"a",tr("act_select")},{"plus",tr("shortcut_review")}});
}

void ShortcutEditor::draw_browser() {
    const auto& fg = ui.active_fonts();
    const auto& tr = ui.i18n_;
    ui.draw_text(fg.body,tr("shortcut_file"),640,44,kTextPrimary,true,true);
    ui.draw_text(fg.small,fit(fg.small,directory_,1096),88,105,kTextMuted,false,true);
    const int first = cursor_/rows*rows;
    for (int i=0; i<rows && first+i<int(files_.size()); ++i) {
        const auto r = file_rect(i);
        const auto& item = files_[first+i];
        const bool active = cursor_ == first+i;
        ui.draw_rounded_card(r,active ? kCardFocus : kCardColor,active ? kBorderFocus : kBorderNormal,8,active ? 3 : 1);
        ui.draw_text(fg.body,fit(fg.body,item.name,990),r.x+22,r.y+r.h/2,kTextPrimary,false,true);
        if (item.folder) ui.draw_text(fg.body,">",r.x+r.w-36,r.y+r.h/2,kBorderFocus,true,true);
    }
    for (auto r : {prev_page,next_page}) {
        ui.draw_rounded_card(r,kCardColor,kBorderNormal,8,1);
        ui.draw_icon("buttons",r.x == prev_page.x ? "l" : "r",r.x+42,r.y+11,32,32);
    }
    auto pages = std::to_string(cursor_/rows+1) + " / " + std::to_string(std::max(1,(int(files_.size())+rows-1)/rows));
    ui.draw_text(fg.small,pages,640,610,kTextMuted,true,true);
    ui.draw_footer({{"b",tr("act_back")}}, {{"a",tr("act_select")}});
}

void ShortcutEditor::draw_confirmation() {
    const auto& fg = ui.active_fonts();
    const auto& tr = ui.i18n_;
    ui.draw_rounded_card({206,110,868,492},kHintBgColor,kBorderNormal,16,2);
    ui.draw_text(fg.body,tr("shortcut_confirm"),640,160,kTextPrimary,true,true);
    ui.deko_.draw_texture(texture_,264,201,256,256);
    draw_title_lines([&](const auto& line, int y) {
        ui.draw_text(fg.body,line,560,y,kTextPrimary,false,true);
    },fg.body,game_.title,462,246);
    ui.draw_text(fg.small,tr("shortcut_icon"),560,307,kTextMuted);
    ui.draw_text(fg.small,fit(fg.small,source_label(),462),560,334,kTextPrimary);
    ui.draw_text(fg.small,tr("shortcut_bg"),560,382,kTextMuted);
    ui.draw_rounded_card({560,411,34,28},swatch(preview_.color),kBorderNormal,5,1);
    auto color = shortcut::hex(preview_.color);
    if (!selection_) color = tr("shortcut_accent") + "  ·  " + color;
    ui.draw_text(fg.body,color,610,425,kTextPrimary,false,true);
    ui.draw_rounded_card(cancel_button,kCardColor,kBorderNormal,10,1);
    ui.draw_rounded_card(confirm_button,kCardFocus,kBorderFocus,10,2);
    ui.draw_button_hint("b",tr("act_back"),cancel_button.x+24,520);
    ui.draw_button_hint("a",tr("shortcut_save"),confirm_button.x+24,520);
}

} // namespace switchlink
