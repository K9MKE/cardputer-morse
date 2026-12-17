// SPDX-License-Identifier: GPL-3.0-or-later
// Paddle or straight key, read through the Linux GPIO character device
// (uAPI v2), with no extra libraries.
//
// Wiring (see docs/wiring.md): tip/dit and ring/dah to two GPIO lines,
// sleeve to GND. Grove port: G14/G15. Key cap on the top header: G26/G23.
// Contacts pull the line to ground; we enable the internal pull-ups and
// treat a low line as "pressed". Edges are debounced: levels are read once
// the lines have been quiet for kSettleMs. That filters contact bounce and
// the short blips of a plug going in or out; a longer short still keys.
//
// Overrides: CM_GPIO_CHIP (default /dev/gpiochip0), CM_GPIO_DIT,
// CM_GPIO_DAH.
#include <fcntl.h>
#include <linux/gpio.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <atomic>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

#include "core/audio_engine.h"
#include "core/log.h"
#include "platform/platform.h"

namespace platform {
namespace {

constexpr int kSettleMs = 2;

int env_int(const char *name, int def) {
    const char *v = std::getenv(name);
    return (v && *v) ? std::atoi(v) : def;
}

class GpioPaddle : public PaddleIn {
public:
    explicit GpioPaddle(morse::AudioEngine &e) : engine_(e) {}
    ~GpioPaddle() override { stop(); }

    void set_lines(int dit, int dah, const std::string &where) override {
        cfg_dit_ = dit;
        cfg_dah_ = dah;
        where_ = where;
    }

    bool start() override {
        const char *chip = std::getenv("CM_GPIO_CHIP");
        if (!chip || !*chip) chip = "/dev/gpiochip0";
        dit_line_ = env_int("CM_GPIO_DIT", cfg_dit_);
        dah_line_ = env_int("CM_GPIO_DAH", cfg_dah_);

        int chip_fd = open(chip, O_RDONLY | O_CLOEXEC);
        if (chip_fd < 0) {
            status_ = std::string("No GPIO: ") + std::strerror(errno);
            morse::log::info("paddle: %s: %s", chip, status_.c_str());
            return false;
        }
        gpio_v2_line_request req{};
        req.offsets[0] = static_cast<__u32>(dit_line_);
        req.offsets[1] = static_cast<__u32>(dah_line_);
        req.num_lines = 2;
        std::snprintf(req.consumer, sizeof(req.consumer), "cardputer-morse");
        req.config.flags = GPIO_V2_LINE_FLAG_INPUT | GPIO_V2_LINE_FLAG_BIAS_PULL_UP |
                           GPIO_V2_LINE_FLAG_EDGE_RISING | GPIO_V2_LINE_FLAG_EDGE_FALLING;
        req.event_buffer_size = 64;
        int rc = ioctl(chip_fd, GPIO_V2_GET_LINE_IOCTL, &req);
        close(chip_fd);
        if (rc < 0) {
            status_ = where_ + " pins busy: " + std::strerror(errno);
            morse::log::info("paddle: %s", status_.c_str());
            return false;
        }
        line_fd_ = req.fd;
        read_levels();
        running_ = true;
        thread_ = std::thread([this] { loop(); });
        status_ = "Paddle on " + where_ + " (G" + std::to_string(dit_line_) + "/G" + std::to_string(dah_line_) + ")";
        morse::log::info("paddle: %s lines %d (dit) and %d (dah)", chip, dit_line_, dah_line_);
        return true;
    }

    void stop() override {
        running_ = false;
        if (thread_.joinable()) thread_.join();
        if (line_fd_ >= 0) close(line_fd_);
        line_fd_ = -1;
    }

    std::string status() const override { return status_; }

private:
    void read_levels() {
        gpio_v2_line_values v{};
        v.mask = 0x3;
        if (ioctl(line_fd_, GPIO_V2_LINE_GET_VALUES_IOCTL, &v) == 0) {
            // Active low: a closed contact reads 0.
            const bool dit = !(v.bits & 0x1), dah = !(v.bits & 0x2);
            morse::log::debug_line("paddle dit=%d dah=%d", dit, dah);
            engine_.set_paddles(dit, dah);
        }
    }

    void loop() {
        pollfd p{line_fd_, POLLIN, 0};
        while (running_) {
            int r = ::poll(&p, 1, 100);
            if (r <= 0) continue;
            gpio_v2_line_event ev[16];
            ssize_t n = read(line_fd_, ev, sizeof(ev));
            if (n <= 0) continue;
            // Wait until the lines have been quiet for kSettleMs, then read
            // both levels once. A glitch shorter than that never reaches the
            // keyer.
            while (running_ && ::poll(&p, 1, kSettleMs) > 0) {
                if (read(line_fd_, ev, sizeof(ev)) <= 0) break;
            }
            read_levels();
        }
    }

    morse::AudioEngine &engine_;
    int cfg_dit_ = 14, cfg_dah_ = 15;
    std::string where_ = "Grove";
    int dit_line_ = 14, dah_line_ = 15;
    int line_fd_ = -1;
    std::atomic<bool> running_{false};
    std::thread thread_;
    std::string status_ = "Paddle not started";
};

}  // namespace

std::unique_ptr<PaddleIn> make_paddle_in(morse::AudioEngine &engine) {
    return std::make_unique<GpioPaddle>(engine);
}

}  // namespace platform
