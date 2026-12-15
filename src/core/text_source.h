// SPDX-License-Identifier: GPL-3.0-or-later
// Text to play in Morse from the internet, all free and key-less:
// RSS and Atom news feeds, ARRL W1AW bulletins, and public-domain books
// from Project Gutenberg (searched through the Gutendex API).
#pragma once

#include <atomic>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace morse {

// ---------------------------------------------------------------- fetching
// Download a URL with curl (or wget). Blocking; returns false with `err`
// set on failure. Only http(s) URLs without quotes are accepted.
bool fetch_url(const std::string &url, std::string &body, std::string &err, int timeout_s = 20);

// Runs fetch_url on a thread; poll finished() from the UI. Destroying it
// never waits: a download still running is left to finish on its own.
class AsyncFetch {
public:
    ~AsyncFetch();
    void start(const std::string &url, int timeout_s = 20);
    bool busy() const { return state_ && !state_->done; }
    // True once, when a started fetch has finished (then read ok/body/error).
    bool finished();
    bool ok() const { return ok_; }
    const std::string &body() const { return body_; }
    const std::string &error() const { return err_; }

private:
    struct State {
        std::atomic<bool> done{false};
        bool ok = false;
        std::string body, err;
    };
    std::shared_ptr<State> state_;
    bool ok_ = false;
    std::string body_, err_;
};

// Offline copies of downloaded pages, keyed by URL, so news and bulletins
// can be played without a connection.
class WebCache {
public:
    explicit WebCache(std::string dir = default_dir()) : dir_(std::move(dir)) {}
    static std::string default_dir();  // ~/.cache/cardputer-morse/web
    void put(const std::string &url, const std::string &body) const;
    // The saved copy and when it was saved; false if there is none.
    bool get(const std::string &url, std::string &body, long *saved_at = nullptr) const;

private:
    std::string path(const std::string &url) const;
    std::string dir_;
};

// ---------------------------------------------------------------- text
// Decode HTML/XML entities and remove tags; paragraphs become spaces.
std::string strip_html(const std::string &s);
// Upper-case and keep only what Morse can send; other characters are
// dropped or mapped (curly quotes, dashes), whitespace collapsed.
std::string to_morse_text(const std::string &s);

// ---------------------------------------------------------------- feeds
struct FeedItem {
    std::string title;
    std::string text;  // plain text (description or summary)
    std::string link;
};

// RSS 2.0 <item> or Atom <entry> elements.
std::vector<FeedItem> parse_feed(const std::string &xml);

// A news source: an RSS/Atom feed, or a W1AW bulletin archive page.
struct NewsSource {
    std::string name;
    std::string url;
    bool w1aw = false;
};
// From data/feeds.txt and ~/.config/cardputer-morse/feeds.txt. Lines are
// "name|url", or "name|w1aw|archive-url" for W1AW bulletins.
std::vector<NewsSource> load_news_sources(const std::vector<std::string> &files);

// Bulletin links on an ARRL W1AW archive page, newest first: (code, url).
std::vector<std::pair<std::string, std::string>> w1aw_links(const std::string &html);
// The bulletin itself from its page: from "QST de W1AW" to "NNNN".
std::string w1aw_text(const std::string &html);

// ---------------------------------------------------------------- books
struct BookInfo {
    int id = 0;
    std::string title;
    std::string author;
};

// Curated list, "id|title|author" per line.
std::vector<BookInfo> load_book_list(const std::string &file);
// Gutendex search results (JSON).
std::vector<BookInfo> parse_gutendex(const std::string &json);
std::string gutendex_search_url(const std::string &query);
std::string gutenberg_text_url(int id);
// The book text without Project Gutenberg's header and licence footer.
std::string gutenberg_body(const std::string &text);
// Where the story starts: the first chapter heading that is followed by
// real text, skipping the contents, preface and so on. 0 if unsure.
size_t story_start(const std::string &body);

// Downloaded books and where you left off.
class Bookshelf {
public:
    explicit Bookshelf(std::string dir);
    static std::string default_dir();  // ~/morse-books
    std::string path_for(int id) const;
    bool has(int id) const;
    // Load a downloaded book as Morse text.
    std::string load(int id) const;
    // Save raw downloaded text (header stripped and cleaned).
    bool store(int id, const std::string &raw, const BookInfo &info);
    std::vector<BookInfo> books() const;  // downloaded, most recent first
    size_t position(int id) const;
    void set_position(int id, size_t pos);

private:
    void load_index();
    void save_index() const;
    void import_own_books();
    std::string dir_;
    struct Entry {
        BookInfo info;
        size_t pos = 0;
    };
    std::vector<Entry> index_;
};

}  // namespace morse
