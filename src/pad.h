// Sends motor levels to the first connected XInput controller from its own
// thread, so a slow Bluetooth write can never stutter the simulator.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "breather.h"
#include <windows.h>
#include <xinput.h>
#include <algorithm>
#include <atomic>
#include <thread>

namespace padrumble {

class Pad {
public:
    ~Pad() { stop(); }

    void start() {
        if (thread_.joinable()) return;
        run_ = true;
        set(0, 0);
        thread_ = std::thread([this] { loop(); });
    }

    void stop() {
        run_ = false;
        if (thread_.joinable()) thread_.join();
    }

    void set(float heavy, float light) {
        // Coarse steps, so tiny changes nobody can feel cause no Bluetooth traffic.
        const auto word = [](float v) {
            return uint32_t(std::clamp(v, 0.0f, 1.0f) * kSteps + 0.5f) * 65535u / kSteps;
        };
        target_ = (word(heavy) << 16) | word(light);
        lastSet_ = GetTickCount64();
    }

    void setBreak(uint32_t ms) { breakMs_ = ms; }

    bool connected() const { return slot_ >= 0; }
    unsigned writes() const { return writes_; }

    // Slowest write in ms since the last call.
    unsigned takeSlowest() { return slowest_.exchange(0); }

private:
    static constexpr uint32_t kSteps = 40;
    static constexpr ULONGLONG kMinGap = 40;   // ms between writes, 25 per second at most

    void loop() {
        Breather breather;
        uint32_t sent = 0;
        ULONGLONG lastSend = 0, lastSearch = 0;
        while (run_) {
            Sleep(breather.resting() ? 5 : 20);
            const ULONGLONG now = GetTickCount64();
            if (slot_ < 0) {
                if (lastSearch && now - lastSearch < 2000) continue;
                lastSearch = now;
                for (int i = 0; i < 4 && slot_ < 0; ++i) {
                    XINPUT_STATE st{};
                    if (XInputGetState(i, &st) == ERROR_SUCCESS) slot_ = i;
                }
                if (slot_ < 0) continue;
                sent = 0; lastSend = 0;
            }
            // If the sim stops updating (loading, frozen), silence the motors.
            const ULONGLONG set = lastSet_;
            const bool wasResting = breather.resting();
            const uint32_t want = breather.apply((now > set && now - set > 300) ? 0u : target_.load(), now, breakMs_);
            // A break can be shorter than the usual gap, so its start and end go out at once.
            const bool edge = breather.resting() != wasResting;
            if (!edge && now - lastSend < kMinGap) continue;
            // A steady level is repeated now and then in case the pad lets it lapse.
            if (want == sent && now - lastSend < 1000) continue;
            if (!send(want)) { slot_ = -1; continue; }
            sent = want; lastSend = now;
        }
        if (slot_ >= 0) send(0);
        slot_ = -1;
    }

    bool send(uint32_t v) {
        XINPUT_VIBRATION vib{WORD(v >> 16), WORD(v & 0xFFFF)};
        const ULONGLONG begin = GetTickCount64();
        const bool ok = XInputSetState(DWORD(slot_.load()), &vib) == ERROR_SUCCESS;
        slowest_ = std::max(slowest_.load(), unsigned(GetTickCount64() - begin));
        ++writes_;
        return ok;
    }

    std::thread thread_;
    std::atomic<bool> run_{false};
    std::atomic<int> slot_{-1};
    std::atomic<uint32_t> target_{0}, breakMs_{200};
    std::atomic<ULONGLONG> lastSet_{0};
    std::atomic<unsigned> writes_{0}, slowest_{0};
};

} // namespace padrumble
