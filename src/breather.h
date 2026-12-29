// Some controllers drop a vibration that never pauses: an EasySMX D05 over
// Bluetooth goes quiet after about a minute, with no error reported. This adds a
// short silence to long, gentle vibration. Strong effects are never held back.
#pragma once
#include <cstdint>

namespace padrumble {

class Breather {
public:
    static constexpr uint64_t kRunMs = 15000;
    static constexpr uint32_t kStrong = 65535 * 3 / 10;

    // level holds the heavy motor in the high 16 bits and the light one in the low.
    // restMs is the length of each silence; 0 turns them off.
    uint32_t apply(uint32_t level, uint64_t nowMs, uint32_t restMs) {
        if (level == 0) { running_ = resting_ = false; return 0; }
        const bool strong = (level >> 16) >= kStrong || (level & 0xFFFF) >= kStrong;
        if (resting_) {
            if (!strong && nowMs - since_ < restMs) return 0;
            resting_ = running_ = false;
        }
        if (!running_) { running_ = true; since_ = nowMs; }
        if (!strong && restMs > 0 && nowMs - since_ >= kRunMs) {
            resting_ = true;
            since_ = nowMs;
            return 0;
        }
        return level;
    }

    bool resting() const { return resting_; }

private:
    bool running_ = false, resting_ = false;
    uint64_t since_ = 0;
};

} // namespace padrumble
