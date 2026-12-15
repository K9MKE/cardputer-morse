// SPDX-License-Identifier: GPL-3.0-or-later
// QSO simulator: you call CQ, a made-up station answers, and the two of you
// have a short ragchew: calls and reports, then rig and weather, then 73.
//
// The simulator reads each over you send loosely, the way a person would:
// it picks out its own call, your report, name and QTH wherever they are,
// and answers to what it heard, so what it says back shows how well your
// sending copied.
#pragma once

#include <random>
#include <string>
#include <vector>

#include "exchange.h"

namespace morse {

// What the simulator picked out of one over.
struct HeardOver {
    bool cq = false;      // CQ (or QRZ? as a call)
    bool again = false;   // AGN, ?, QRZ?, PSE RPT: asks for a repeat
    bool closing = false; // 73, SK, CUL, GB, TNX FER QSO
    bool qrs = false, qrq = false;  // asks to send slower or faster
    bool qrl = false;     // QRL? before a CQ
    std::vector<std::string> calls;  // anything shaped like a callsign
    std::string to_call;  // the call just before DE: who you are calling
    std::string de_call;  // the call just after DE: your own
    std::vector<std::string> asks;   // NAME? QTH? RST?: what to send again
    std::string rst, name, qth, rig;
    // Something new in it: a report, name, QTH, rig or closing.
    bool has_content() const { return !rst.empty() || !name.empty() || !qth.empty() || !rig.empty() || closing; }
};

// Pick an over apart. `text` is what was decoded from your keying.
HeardOver parse_over(const std::string &text);

// True for something shaped like a callsign: letters and digits, with a
// digit after the first character and a letter after the last digit (W1AW,
// K9MKE, VE3ABC, 2E0XYZ), optionally with /P, /M or a prefix.
bool looks_like_call(const std::string &word);

struct QsoPartner {
    std::string call, name, city, state, rst, rig, pwr, ant, wx, temp, extra;
    int wpm_offset = 0, hz_offset = 0;  // how they sound, against your settings
};

class QsoSim {
public:
    enum class Stage { CallCq, Answer, Ragchew, Close, Done };

    // `hour` is the local hour (0..23), for GM, GA or GE.
    QsoSim(MyStation me, unsigned seed, int hour = 12);

    // What the other station sends back after your over, and a hint for
    // what you send next. Text is empty when nobody answers.
    struct Reply {
        std::string text, hint;
    };
    Reply on_over(const std::string &sent);

    // Start again with a new station.
    void restart();

    Stage stage() const { return stage_; }
    const QsoPartner &partner() const { return p_; }
    const std::string &last_sent() const { return last_; }
    // What the station copied from you: your name, QTH and report.
    const std::string &heard_name() const { return heard_name_; }
    const std::string &heard_qth() const { return heard_qth_; }
    const std::string &heard_rst() const { return heard_rst_; }
    bool heard_call_right() const { return call_right_; }
    // Your call as they copied it, empty before they answer.
    const std::string &their_copy_of_my_call() const { return mycall_; }
    // WPM change asked for with QRS (down) and QRQ (up).
    int speed_change() const { return speed_change_; }
    std::string start_hint() const;

private:
    Reply first_over(const HeardOver &h);
    Reply second_over(const HeardOver &h);
    Reply closing_over(const HeardOver &h);
    Reply answer_asks(const HeardOver &h);
    std::string call_fixes(const HeardOver &h);  // SRI / MY CALL notes after a correction
    std::string call_note() const;
    std::string greeting() const;
    std::string you() const;  // your name if they copied it, else OM

    MyStation me_;
    std::mt19937 rng_;
    int hour_;
    Stage stage_ = Stage::CallCq;
    QsoPartner p_;
    std::string last_, heard_name_, heard_qth_, heard_rst_, heard_rig_;
    std::string mycall_;  // your call as they copied it from your CQ
    bool call_right_ = false, asked_name_ = false, asked_rst_ = false;
    int speed_change_ = 0;
};

}  // namespace morse
