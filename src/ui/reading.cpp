// SPDX-License-Identifier: GPL-3.0-or-later
// News and books in Morse: RSS feeds, W1AW bulletins and public-domain
// books from Project Gutenberg, played word by word.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "core/log.h"
#include "core/morse_table.h"
#include "core/text_source.h"
#include "ui/app.h"
#include "ui/theme.h"

namespace ui {

using platform::KeyEvent;

namespace {

std::string config_dir() {
    const char *home = std::getenv("HOME");
    return std::string(home && *home ? home : ".") + "/.config/cardputer-morse";
}

// A scrolling list of rows (name on the left, note on the right).
class ListView {
public:
    void build(lv_obj_t *parent, int y, int h) {
        list_ = box(parent, 0, y, kScreenW, h);
        lv_obj_add_flag(list_, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scrollbar_mode(list_, LV_SCROLLBAR_MODE_OFF);
        lv_obj_set_style_pad_all(list_, 4, 0);
        lv_obj_set_style_pad_row(list_, 2, 0);
        lv_obj_set_flex_flow(list_, LV_FLEX_FLOW_COLUMN);
        rows_.clear();
    }
    void clear() {
        if (list_) lv_obj_clean(list_);
        rows_.clear();
    }
    void add(const std::string &name, const std::string &note, lv_color_t col = color::text()) {
        lv_obj_t *row = lv_obj_create(list_);
        lv_obj_remove_style_all(row);
        lv_obj_set_size(row, kScreenW - 8, 24);
        lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t *n = label(row, name.c_str(), font::body(), col);
        lv_label_set_long_mode(n, LV_LABEL_LONG_DOT);
        lv_obj_set_size(n, note.empty() ? kScreenW - 28 : kScreenW - 130, 18);
        lv_obj_align(n, LV_ALIGN_LEFT_MID, 8, 0);
        if (!note.empty()) {
            lv_obj_t *m = label(row, note.c_str(), font::small(), color::muted());
            lv_obj_align(m, LV_ALIGN_RIGHT_MID, -8, 0);
        }
        rows_.push_back(row);
    }
    void message(const std::string &text, lv_color_t col = color::muted()) {
        clear();
        lv_obj_t *l = label(list_, text.c_str(), font::body(), col);
        lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(l, kScreenW - 16);
    }
    void select(int i) {
        if (rows_.empty()) return;
        sel_ = std::clamp(i, 0, static_cast<int>(rows_.size()) - 1);
        for (size_t k = 0; k < rows_.size(); ++k) set_focused(rows_[k], static_cast<int>(k) == sel_);
        lv_obj_scroll_to_view(rows_[sel_], LV_ANIM_OFF);
    }
    // Up/Down; returns true if handled.
    bool key(int k) {
        if (k == platform::K_UP) {
            select(sel_ - 1);
            return true;
        }
        if (k == platform::K_DOWN) {
            select(sel_ + 1);
            return true;
        }
        return false;
    }
    int selected() const { return sel_; }
    size_t size() const { return rows_.size(); }

private:
    lv_obj_t *list_ = nullptr;
    std::vector<lv_obj_t *> rows_;
    int sel_ = 0;
};

// ------------------------------------------------------------ player
// Plays text word by word at the current speed. Optional progress
// callback (books) is called with the position now and then.
class PlayerScreen : public Screen {
public:
    using Progress = std::function<void(size_t pos, size_t len)>;
    PlayerScreen(std::string name, std::string text, size_t start = 0, Progress progress = nullptr)
        : name_(std::move(name)), text_(std::move(text)), pos_(std::min(start, text_.size())), progress_(std::move(progress)) {}
    ~PlayerScreen() override {
        if (app) app->engine().stop_playback();
        save();
    }

    std::string title() const override { return name_; }
    std::string hints() const override { return "Space pause  Z/C back/skip  Tab hide  Fn+Q/W speed"; }

    void build(lv_obj_t *c) override {
        info_ = label(c, "", font::small(), color::muted());
        lv_obj_set_pos(info_, 6, 2);
        box_ = box(c, 4, 20, kScreenW - 8, kContentH - 22);
        text_lbl_ = label(box_, "", font::large(), color::text());
        lv_label_set_long_mode(text_lbl_, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(text_lbl_, kScreenW - 8);
        lv_obj_align(text_lbl_, LV_ALIGN_BOTTOM_LEFT, 0, 0);
        refresh();
    }

    bool on_key(const KeyEvent &ev) override {
        auto &eng = app->engine();
        switch (ev.key) {
            case ' ':
                paused_ = !paused_;
                if (paused_) {
                    eng.stop_playback();
                    gap_due_ = false;
                }
                refresh();
                return true;
            case platform::K_LEFT:
                eng.stop_playback();
                pos_ = sentence_start(pos_ > 2 ? pos_ - 2 : 0);
                shown_.clear();
                gap_due_ = false;
                refresh();
                return true;
            case platform::K_RIGHT: {
                eng.stop_playback();
                size_t p = text_.find_first_of(".?!", pos_);
                pos_ = p == std::string::npos ? text_.size() : std::min(text_.size(), p + 1);
                while (pos_ < text_.size() && text_[pos_] == ' ') ++pos_;
                shown_.clear();
                gap_due_ = false;
                refresh();
                return true;
            }
            case platform::K_TAB:
                hidden_ = !hidden_;
                refresh();
                return true;
            default: return false;
        }
    }

    void tick() override {
        auto &eng = app->engine();
        if (paused_ || eng.playing()) return;
        if (pos_ >= text_.size()) {
            if (!ended_) {
                ended_ = true;
                refresh();
            }
            return;
        }
        if (gap_due_) {
            gap_due_ = false;
            eng.play_silence(compute_word_gap());
            return;
        }
        // Next word.
        size_t end = text_.find(' ', pos_);
        if (end == std::string::npos) end = text_.size();
        const std::string word = text_.substr(pos_, end - pos_);
        pos_ = std::min(text_.size(), end + 1);
        if (!word.empty()) {
            eng.play_text(word);
            if (!shown_.empty()) shown_ += ' ';
            shown_ += word;
            if (shown_.size() > 300) shown_.erase(0, shown_.size() - 220);
            gap_due_ = true;
        }
        if (++since_save_ >= 25) save();
        refresh();
    }

private:
    double compute_word_gap() const {
        const auto t = morse::compute_timing(app->settings().timing_params());
        return t.word_gap_ms;
    }
    size_t sentence_start(size_t from) const {
        if (from == 0) return 0;
        size_t p = text_.find_last_of(".?!", from - 1);
        if (p == std::string::npos) return 0;
        p += 1;
        while (p < text_.size() && text_[p] == ' ') ++p;
        return p;
    }
    void save() {
        since_save_ = 0;
        if (progress_) progress_(pos_, text_.size());
    }
    void refresh() {
        char buf[96];
        const int pct = text_.empty() ? 100 : static_cast<int>(100.0 * pos_ / text_.size());
        const char *state = ended_ ? "The end" : (paused_ ? "Paused, Space to go on" : "Playing");
        std::snprintf(buf, sizeof(buf), "%s   %d%%%s", state, pct, hidden_ ? "   text hidden" : "");
        lv_label_set_text(info_, buf);
        lv_label_set_text(text_lbl_, hidden_ ? "" : shown_.c_str());
        lv_obj_align(text_lbl_, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    }

    std::string name_, text_, shown_;
    size_t pos_ = 0;
    Progress progress_;
    bool paused_ = false, gap_due_ = false, hidden_ = false, ended_ = false;
    int since_save_ = 0;
    lv_obj_t *info_ = nullptr, *box_ = nullptr, *text_lbl_ = nullptr;
};

// ------------------------------------------------------------ news
class NewsItemsScreen : public Screen {
public:
    explicit NewsItemsScreen(morse::NewsSource src) : src_(std::move(src)) {}
    std::string title() const override { return src_.name; }
    std::string hints() const override { return "Up/Down pick  Enter play  Esc back"; }

    void build(lv_obj_t *c) override {
        list_.build(c, 0, kContentH);
        if (loaded_) {
            show();
        } else {
            list_.message("Downloading...");
            fetch(src_.url);
        }
    }

    void tick() override {
        if (!fetch_.finished()) return;
        // Keep a copy for offline use, or fall back to the last copy.
        std::string body;
        bool ok = fetch_.ok();
        if (ok) {
            body = fetch_.body();
            morse::WebCache().put(url_, body);
            offline_.clear();
        } else {
            long when = 0;
            ok = morse::WebCache().get(url_, body, &when);
            if (ok) {
                char d[40];
                const std::time_t t = when;
                std::strftime(d, sizeof(d), "offline copy, %b %d %H:%M", std::localtime(&t));
                offline_ = d;
            }
        }
        if (opening_ >= 0) {
            // A W1AW bulletin page came back.
            const int i = opening_;
            opening_ = -1;
            std::string t = ok ? morse::to_morse_text(morse::w1aw_text(body)) : "";
            if (t.empty()) {
                show(ok ? "Could not find the bulletin text on that page." : "Could not download: " + fetch_.error());
                return;
            }
            app->push(std::make_unique<PlayerScreen>(bulletins_[i].first, t));
            return;
        }
        loaded_ = true;
        if (!ok) {
            list_.message("Could not download: " + fetch_.error() +
                              ".\nCheck Wi-Fi, then Esc and try again. News > Save all for offline keeps copies.",
                          color::bad());
            return;
        }
        if (src_.w1aw) {
            bulletins_ = morse::w1aw_links(body);
        } else {
            items_ = morse::parse_feed(body);
        }
        show();
    }


    bool on_key(const KeyEvent &ev) override {
        if (list_.key(ev.key)) return true;
        if (ev.key != platform::K_ENTER || list_.size() == 0 || fetch_.busy()) return false;
        const int i = list_.selected();
        if (src_.w1aw) {
            opening_ = i;
            list_.message("Downloading " + bulletins_[i].first + "...");
            fetch(bulletins_[i].second);
            return true;
        }
        if (i == 0) {
            // Everything, W1AW style: items separated by <BT>.
            std::string all;
            for (const auto &it : items_) {
                if (!all.empty()) all += " = ";
                all += it.title + ". " + it.text;
            }
            app->push(std::make_unique<PlayerScreen>(src_.name, morse::to_morse_text(all)));
        } else {
            const auto &it = items_[i - 1];
            app->push(std::make_unique<PlayerScreen>(it.title, morse::to_morse_text(it.title + ". " + it.text)));
        }
        return true;
    }

private:
    void fetch(const std::string &url) {
        url_ = url;
        fetch_.start(url);
    }

    void show(const std::string &note = "") {
        list_.clear();
        if (src_.w1aw) {
            if (bulletins_.empty()) {
                list_.message(note.empty() ? "No bulletins found on the archive page." : note);
                return;
            }
            for (const auto &b : bulletins_) list_.add(b.first, offline_.empty() ? "" : "offline");
        } else {
            if (items_.empty()) {
                list_.message("No stories in this feed.");
                return;
            }
            list_.add("Play all " + std::to_string(items_.size()) + " stories", offline_.empty() ? "" : "offline",
                      color::accent());
            for (const auto &it : items_) list_.add(it.title, "");
        }
        list_.select(0);
    }

    morse::NewsSource src_;
    morse::AsyncFetch fetch_;
    std::string url_, offline_;
    bool loaded_ = false;
    int opening_ = -1;
    std::vector<morse::FeedItem> items_;
    std::vector<std::pair<std::string, std::string>> bulletins_;
    ListView list_;
};

class NewsScreen : public Screen {
public:
    std::string title() const override { return "News in Morse"; }
    std::string hints() const override { return "Up/Down pick  Enter open  Esc back"; }
    void build(lv_obj_t *c) override {
        sources_ = morse::load_news_sources({app->data_dir() + "/feeds.txt", config_dir() + "/feeds.txt"});
        list_.build(c, 0, kContentH);
        if (sources_.empty()) {
            list_.message("No news sources. Add lines to ~/.config/cardputer-morse/feeds.txt.");
            return;
        }
        show();
    }
    bool on_key(const KeyEvent &ev) override {
        if (saving_) return ev.key != platform::K_ESC;  // let Esc leave
        if (message_shown_ && ev.key != platform::K_ESC) {
            message_shown_ = false;
            show();
            return true;
        }
        if (list_.key(ev.key)) return true;
        if (ev.key == platform::K_ENTER && !sources_.empty()) {
            sel_ = list_.selected();
            if (sel_ == 0) {
                start_saving();
            } else {
                app->push(std::make_unique<NewsItemsScreen>(sources_[sel_ - 1]));
            }
            return true;
        }
        return false;
    }

    void tick() override {
        if (!saving_ || !fetch_.finished()) return;
        const auto job = queue_.front();
        queue_.erase(queue_.begin());
        if (fetch_.ok()) {
            morse::WebCache().put(job.first, fetch_.body());
            ++saved_;
            // From a W1AW archive, also save the five newest bulletins.
            if (job.second) {
                auto links = morse::w1aw_links(fetch_.body());
                for (size_t i = 0; i < links.size() && i < 5; ++i) queue_.push_back({links[i].second, false});
            }
        } else {
            ++failed_;
        }
        next_save();
    }

private:
    void show() {
        list_.clear();
        list_.add("Save all for offline", "news + bulletins", color::accent());
        for (const auto &s : sources_) list_.add(s.name, s.w1aw ? "W1AW" : "RSS");
        list_.select(sel_);
    }
    void start_saving() {
        queue_.clear();
        for (const auto &s : sources_) queue_.push_back({s.url, s.w1aw});
        saving_ = true;
        saved_ = failed_ = 0;
        next_save();
    }
    void next_save() {
        if (queue_.empty()) {
            saving_ = false;
            show();
            char buf[80];
            std::snprintf(buf, sizeof(buf), "Saved %d pages for offline%s", saved_,
                          failed_ ? (", " + std::to_string(failed_) + " failed").c_str() : "");
            list_.message(std::string(buf) + ".\nOpen a source as usual; with no network the saved copy plays.",
                          failed_ ? color::bad() : color::good());
            message_shown_ = true;
            return;
        }
        char buf[64];
        std::snprintf(buf, sizeof(buf), "Saving for offline: %d done, %zu to go...", saved_ + failed_, queue_.size());
        list_.message(buf);
        fetch_.start(queue_.front().first);
    }

    morse::AsyncFetch fetch_;
    std::vector<std::pair<std::string, bool>> queue_;
    bool saving_ = false, message_shown_ = false;
    int saved_ = 0, failed_ = 0;

    std::vector<morse::NewsSource> sources_;
    ListView list_;
    int sel_ = 0;
};

// ------------------------------------------------------------ books
std::shared_ptr<morse::Bookshelf> shelf() {
    static auto s = std::make_shared<morse::Bookshelf>(morse::Bookshelf::default_dir());
    return s;
}

// Opens a book: downloads it first if needed.
class BookListScreen : public Screen {
public:
    // With no `query`: your books, Find, then the suggested list.
    explicit BookListScreen(std::string query = "") : query_(std::move(query)) {}
    std::string title() const override { return query_.empty() ? "Books in Morse" : "Search: " + query_; }
    std::string hints() const override { return "Up/Down pick  Enter open  Esc back"; }

    void build(lv_obj_t *c) override {
        list_.build(c, 0, kContentH);
        if (!query_.empty() && !searched_) {
            searched_ = true;
            list_.message("Searching Project Gutenberg...");
            fetch_.start(morse::gutendex_search_url(query_));
            mode_ = Fetch::Search;
            return;
        }
        show();
    }

    void tick() override {
        if (!fetch_.finished()) return;
        if (mode_ == Fetch::Search) {
            mode_ = Fetch::None;
            if (!fetch_.ok()) {
                list_.message("Search failed: " + fetch_.error() + ".", color::bad());
                return;
            }
            results_ = morse::parse_gutendex(fetch_.body());
            show();
        } else if (mode_ == Fetch::Batch) {
            if (!fetch_.ok() || !shelf()->store(pending_.id, fetch_.body(), pending_)) ++batch_failed_;
            next_in_batch();
        } else if (mode_ == Fetch::Book) {
            mode_ = Fetch::None;
            if (!fetch_.ok() || !shelf()->store(pending_.id, fetch_.body(), pending_)) {
                list_.message("Could not download the book: " + (fetch_.ok() ? "disk full?" : fetch_.error()),
                              color::bad());
                return;
            }
            morse::log::info("books: downloaded %d %s", pending_.id, pending_.title.c_str());
            open(pending_);
        }
    }

    bool on_key(const KeyEvent &ev) override {
        if (list_.key(ev.key)) return true;
        if (ev.key != platform::K_ENTER || fetch_.busy() || rows_.empty()) return false;
        const Row &r = rows_[list_.selected()];
        if (r.save_all) {
            batch_.clear();
            for (const auto &b : morse::load_book_list(app->data_dir() + "/books.txt")) {
                if (!shelf()->has(b.id)) batch_.push_back(b);
            }
            batch_failed_ = 0;
            next_in_batch();
            return true;
        }
        if (r.find) {
            app->push(make_book_search_screen());
            return true;
        }
        if (shelf()->has(r.book.id)) {
            open(r.book);
        } else {
            pending_ = r.book;
            mode_ = Fetch::Book;
            list_.message("Downloading " + r.book.title + "...");
            fetch_.start(morse::gutenberg_text_url(r.book.id), 60);
        }
        return true;
    }

private:
    enum class Fetch { None, Search, Book, Batch };

    void next_in_batch() {
        if (batch_.empty()) {
            mode_ = Fetch::None;
            show();
            if (batch_failed_) morse::log::info("books: %d downloads failed", batch_failed_);
            return;
        }
        pending_ = batch_.front();
        batch_.erase(batch_.begin());
        mode_ = Fetch::Batch;
        list_.message("Saving books for offline: " + pending_.title + " (" + std::to_string(batch_.size()) +
                      " more after this)...");
        fetch_.start(morse::gutenberg_text_url(pending_.id), 90);
    }
    std::vector<morse::BookInfo> batch_;
    int batch_failed_ = 0;
    struct Row {
        morse::BookInfo book;
        bool find = false;
        bool save_all = false;
    };

    void show() {
        list_.clear();
        rows_.clear();
        auto add = [&](const morse::BookInfo &b, const std::string &note, lv_color_t col = color::text()) {
            rows_.push_back({b, false});
            list_.add(b.title, note, col);
        };
        if (query_.empty()) {
            auto mine = shelf()->books();
            for (const auto &b : mine) {
                const size_t len = shelf()->load(b.id).size();
                const int pct = len ? static_cast<int>(100.0 * shelf()->position(b.id) / len) : 0;
                add(b, std::to_string(pct) + "% read", color::accent());
            }
            rows_.push_back({{}, true});
            list_.add("Find a book...", "search");
            rows_.push_back({{}, false, true});
            list_.add("Save all suggested books", "offline");
            for (const auto &b : morse::load_book_list(app->data_dir() + "/books.txt")) {
                if (std::none_of(mine.begin(), mine.end(), [&](const morse::BookInfo &m) { return m.id == b.id; })) {
                    add(b, b.author.size() > 15 ? b.author.substr(0, 14) + "." : b.author);
                }
            }
        } else {
            if (results_.empty()) {
                list_.message("No public-domain books found for \"" + query_ + "\".");
                return;
            }
            for (const auto &b : results_) add(b, shelf()->has(b.id) ? "saved" : (b.author.size() > 15 ? b.author.substr(0, 14) + "." : b.author));
        }
        list_.select(std::min<int>(sel_, static_cast<int>(rows_.size()) - 1));
    }

    void open(const morse::BookInfo &b) {
        std::string text = shelf()->load(b.id);
        if (text.empty()) {
            list_.message("That book is empty.", color::bad());
            return;
        }
        sel_ = list_.selected();
        const int id = b.id;
        auto s = shelf();
        app->push(std::make_unique<PlayerScreen>(b.title, std::move(text), s->position(id),
                                                 [s, id](size_t pos, size_t) { s->set_position(id, pos); }));
    }

    std::string query_;
    bool searched_ = false;
    Fetch mode_ = Fetch::None;
    morse::AsyncFetch fetch_;
    morse::BookInfo pending_;
    std::vector<morse::BookInfo> results_;
    std::vector<Row> rows_;
    ListView list_;
    int sel_ = 0;
};

class BookSearchScreen : public Screen {
public:
    std::string title() const override { return "Find a book"; }
    std::string hints() const override { return "Type a title or author  Enter search  Esc back"; }
    bool wants_text() const override { return true; }
    void build(lv_obj_t *c) override {
        lv_obj_t *t = label(c, "Search Project Gutenberg", font::body(), color::muted());
        lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 16);
        input_ = label(c, "_", font::large(), color::text());
        lv_obj_align(input_, LV_ALIGN_CENTER, 0, 0);
        lv_obj_t *n = label(c, "Free public-domain books, no account needed", font::small(), color::muted());
        lv_obj_align(n, LV_ALIGN_BOTTOM_MID, 0, -8);
        refresh();
    }
    bool on_key(const KeyEvent &ev) override {
        if (ev.key == platform::K_ENTER) {
            if (!q_.empty()) app->push(std::make_unique<BookListScreen>(q_));
            return true;
        }
        if (ev.key == platform::K_BACKSPACE) {
            if (!q_.empty()) q_.pop_back();
        } else if (ev.key >= 32 && ev.key < 127 && q_.size() < 30) {
            q_ += static_cast<char>(ev.key);
        } else {
            return false;
        }
        refresh();
        return true;
    }

private:
    void refresh() { lv_label_set_text(input_, (q_ + "_").c_str()); }
    std::string q_;
    lv_obj_t *input_ = nullptr;
};

}  // namespace

std::unique_ptr<Screen> make_news_screen() { return std::make_unique<NewsScreen>(); }
std::unique_ptr<Screen> make_books_screen() { return std::make_unique<BookListScreen>(); }
std::unique_ptr<Screen> make_book_search_screen() { return std::make_unique<BookSearchScreen>(); }

}  // namespace ui
