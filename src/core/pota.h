// SPDX-License-Identifier: GPL-3.0-or-later
// Example POTA contacts to listen to and read along with. Activators and
// parks come from the live POTA spot list (api.pota.app) when there is a
// connection, kept on the device so they work offline later; hunters and
// the back-and-forth are made up.
#pragma once

#include <random>
#include <string>
#include <vector>

namespace morse {

struct Activator {
    std::string call, ref, park, state;  // state: "CA", "ON", or empty for DX
    int seen = 1;                        // times spotted
};

// The live spot feed.
inline const char *pota_spots_url() { return "https://api.pota.app/spot/activator"; }

// Parse the spot feed (a JSON array). CW spots first.
std::vector<Activator> parse_pota_spots(const std::string &json);

// Activators seen so far, saved as "call|ref|park|state|seen" lines.
class ActivatorStore {
public:
    explicit ActivatorStore(std::string path = default_path()) : path_(std::move(path)) {}
    static std::string default_path();  // ~/.cache/cardputer-morse/pota_activators.txt
    void load();
    bool save() const;
    // Add spots; an activator already known at that park counts once more.
    // Keeps the 500 seen most.
    void merge(const std::vector<Activator> &spots);
    // Add activators not yet known, without counting them as seen again
    // (for the built-in list).
    void add_missing(const std::vector<Activator> &more);
    const std::vector<Activator> &all() const { return list_; }

private:
    std::string path_;
    std::vector<Activator> list_;
};

// A made-up activator for when nothing has been downloaded yet.
Activator random_activator(std::mt19937 &rng);

struct QsoLine {
    int who;  // 0 the activator, 1.. a hunter
    std::string call;  // who is sending
    std::string text;
};

// A short run at a park: a CQ, 3 to 5 contacts with hunters, sometimes a
// park-to-park or a repeat, then QRT.
std::vector<QsoLine> make_pota_run(const Activator &act, std::mt19937 &rng);

}  // namespace morse
