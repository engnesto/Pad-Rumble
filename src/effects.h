// Turns simulator state into two motor levels. No X-Plane or Windows calls here,
// so it can be tested on its own (tests/test_effects.cpp).
#pragma once
#include "settings.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace padrumble {

constexpr int kGear = 10;

struct SimState {
    bool  active = true;         // false when paused, in replay or crashed
    bool  onGround = false;
    bool  hasShaker = false;     // aircraft is fitted with a stick shaker
    bool  retractable = false;
    bool  stallWarning = false;
    float aoaDeg = 0;
    float warnAoaDeg = 0;        // aircraft's stall warning angle, 0 if unknown
    float groundspeed = 0;       // m/s
    float verticalSpeed = 0;     // m/s, negative is down
    int   surface = 0;           // sim/flightmodel/ground/surface_texture_type
    bool  wheelOnGround[kGear] = {};
    float gearDeploy[kGear] = {};
    bool  cessna = false;        // enables the engine and flap effects below
    float rpm = 0;
    bool  flapsMoving = false;
};

struct Motors { float heavy = 0, light = 0; };

class Effects {
public:
    // Call after an aircraft or airport load so spawning is not felt as a landing.
    void reset() { *this = Effects(); }

    // Gains scale each effect; 1 is the tuned default, 0 switches it off.
    Motors update(const SimState& s, float dt, const Gains& gains = Gains()) {
        if (!s.active) return {};
        gain_ = gains;
        dt = std::clamp(dt, 0.0f, 0.1f);
        clock_ += dt;
        const bool settling = clock_ < 2.0f;

        updateGear(s, dt, settling);
        updateTouchdown(s, dt, settling);
        const Motors ground = scaled(groundRoll(s, dt), kRoll);
        const Motors stall = scaled(stallEffect(s, dt), kStall);

        Motors base = ground;
        if (s.cessna) {
            trackTakeoff(s, dt);
            const Motors engine = engineEffect(s, dt, settling);
            base.heavy = std::max(base.heavy, engine.heavy);
            base.light = std::max(base.light, engine.light);
            if (s.flapsMoving && !settling) base.light = std::max(base.light, 0.24f * gain_.v[kFlaps]);
        }
        if (gearMoving_) {
            base.heavy = std::max(base.heavy, 0.30f * gain_.v[kGearFx]);
            base.light = std::max(base.light, 0.12f * gain_.v[kGearFx]);
        }
        // A stall is the cue that matters most, so everything else steps back.
        if (stall.heavy > 0 || stall.light > 0) { base.heavy *= 0.3f; base.light *= 0.3f; }

        Motors thump;
        if (thumpLeft_ > 0) {
            thump = {thumpLevel_, thumpLevel_ * 0.5f};
            thumpLeft_ -= dt;
        }
        return {std::min(1.0f, std::max({base.heavy, stall.heavy, thump.heavy})),
                std::min(1.0f, std::max({base.light, stall.light, thump.light}))};
    }

private:
    Motors scaled(Motors m, Fx fx) const { return {m.heavy * gain_.v[fx], m.light * gain_.v[fx]}; }

    void startThump(float level, float seconds, Fx fx) {
        level = std::min(1.0f, level * gain_.v[fx]);
        if (level <= 0) return;
        if (thumpLeft_ > 0 && level < thumpLevel_) return;
        thumpLevel_ = level;
        thumpLeft_ = seconds;
    }

    void updateGear(const SimState& s, float dt, bool settling) {
        gearMoving_ = false;
        for (int i = 0; i < kGear; ++i) {
            const float now = s.gearDeploy[i];
            const bool changed = haveGear_ && std::fabs(now - lastGear_[i]) > 1e-5f;
            lastGear_[i] = now;
            if (!s.retractable || settling) { moveHold_[i] = 0; continue; }
            if (changed) moveHold_[i] = 0.15f;
            else moveHold_[i] = std::max(0.0f, moveHold_[i] - dt);
            if (moveHold_[i] <= 0) continue;
            if (now >= 0.999f || now <= 0.001f) {   // reached the lock
                startThump(0.75f, 0.18f, kGearFx);
                moveHold_[i] = 0;
            } else {
                gearMoving_ = true;
            }
        }
        haveGear_ = true;
    }

    void updateTouchdown(const SimState& s, float dt, bool settling) {
        // Contact kills the sink rate within a frame, so remember recent descent.
        const float sink = std::max(0.0f, -s.verticalSpeed);
        recentSink_ = std::max(sink, recentSink_ - 6.0f * dt);
        for (int i = 0; i < kGear; ++i) {
            if (!s.wheelOnGround[i]) { airTime_[i] += dt; continue; }
            if (!settling && airTime_[i] > 0.5f) {
                // About 0.5 m/s is a greaser, 3 m/s (600 fpm) is a hard landing.
                const float hit = std::clamp(recentSink_ / 3.0f, 0.0f, 1.0f);
                startThump(0.30f + 0.70f * hit, 0.15f + 0.25f * hit, kTouchdown);
            }
            airTime_[i] = 0;
        }
    }

    Motors groundRoll(const SimState& s, float dt) {
        if (!s.onGround || s.groundspeed < 1.0f) return {};
        float heavy, light;
        switch (s.surface) {
            case 4: case 11:         heavy = 0.45f; light = 0.15f; break; // grass, ground
            case 5: case 7:          heavy = 0.45f; light = 0.25f; break; // dirt, lake bed
            case 6:                  heavy = 0.35f; light = 0.50f; break; // gravel
            case 1: case 8:          heavy = 0.20f; light = 0.08f; break; // water, snow
            default:                 heavy = 0.10f; light = 0.22f; break; // paved
        }
        const float speed = std::min(1.0f, s.groundspeed / 30.0f);
        const float level = 0.35f + 0.65f * speed;
        // New random bump strength several times a second, quicker when faster.
        bumpLeft_ -= dt;
        if (bumpLeft_ <= 0) {
            bumpLeft_ = 0.16f - 0.10f * speed;
            bump_ = 0.5f + 0.5f * random01();
        }
        return {heavy * level * bump_, light * level * bump_};
    }

    // Starts the takeoff hum on the very frame the wheels leave, so it follows the
    // ground roll without a gap. A bounce does not count, because it needs a few
    // seconds on the ground first; a brief skip on takeoff simply starts it again.
    void trackTakeoff(const SimState& s, float dt) {
        takeoffTime_ += dt;
        if (s.onGround) { groundTime_ += dt; liftTime_ = 0; return; }
        if (liftTime_ == 0 && groundTime_ > 3.0f) takeoffTime_ = 0;
        liftTime_ += dt;
        if (liftTime_ >= 0.5f) groundTime_ = 0;
    }

    // 1 while the hum should play, fading over its last 3 seconds.
    static float humFade(float seconds, float elapsed) {
        return std::clamp((seconds - elapsed) / 3.0f, 0.0f, 1.0f);
    }

    // Below idle a piston engine rocks on its mounts: chugging while cranking,
    // a kick when it catches, and a shudder as it winds down and stops.
    Motors engineEffect(const SimState& s, float dt, bool settling) {
        const float rpm = std::max(0.0f, s.rpm);
        if (rpm < 40) {
            if (ranUp_ && !settling) startThump(0.60f, 0.18f, kEngine);   // final rock-back
            ranUp_ = false;
        } else if (rpm > 450 && !ranUp_) {
            ranUp_ = true;
            humTime_ = 0;
            if (!settling) catchLeft_ = kCatch;
        }
        if (settling || rpm < 5) { catchLeft_ = 0; return {}; }

        // Two power strokes per turn, capped at what the motors can reproduce.
        firePhase_ = std::fmod(firePhase_ + std::min(7.0f, rpm / 30.0f) * dt, 1.0f);
        const float pulse = 0.5f + 0.5f * std::sin(firePhase_ * 6.2832f);

        float rough = std::min(1.0f, rpm / 60.0f) * std::clamp((600.0f - rpm) / 150.0f, 0.0f, 1.0f);
        rough *= s.onGround ? 0.60f : 0.20f;                     // gentle if windmilling
        if (catchLeft_ > 0) {
            rough = std::max(rough, 0.85f * catchLeft_ / kCatch);
            catchLeft_ -= dt;
        }
        Motors m = scaled({rough * (0.35f + 0.65f * pulse), rough * 0.35f}, kEngine);
        if (rpm >= 450) {
            humTime_ += dt;
            // "Always" covers all time on the ground, so the hum is back after a landing.
            // In the air the takeoff duration decides.
            const float start = gain_.humSeconds > 0 ? humFade(gain_.humSeconds, humTime_)
                              : s.onGround ? 1.0f : 0.0f;
            const float left = std::max(start, humFade(gain_.takeoffSeconds, takeoffTime_));
            m.light = std::max(m.light, (0.09f + 0.07f * std::min(1.0f, rpm / 2700.0f)) * gain_.v[kHum] * left);
        }
        return m;
    }

    Motors stallEffect(const SimState& s, float dt) {
        if (s.onGround) { stallHold_ = 0; return {}; }
        if (s.stallWarning) {
            if (stallHold_ <= 0) { stallAoa_ = s.aoaDeg; stallClock_ = 0; }
            stallHold_ = 0.3f;                                   // rides out flicker
        }
        const float warnAoa = s.warnAoaDeg > 0 ? s.warnAoaDeg : stallAoa_;
        if (!s.stallWarning && stallHold_ > 0) {
            // The warning can drop out in a deep stall, so the wing decides the end.
            const bool stillStalled = !s.hasShaker && s.aoaDeg > warnAoa && s.aoaDeg < 60;
            if (!stillStalled) stallHold_ -= dt;
        }
        if (stallHold_ <= 0) return {};
        stallClock_ += dt;
        if (s.hasShaker) {
            const bool on = std::fmod(stallClock_, 0.14f) < 0.09f;
            return on ? Motors{1.0f, 0.9f} : Motors{0.15f, 0.0f};
        }
        // No shaker: a buffet that is plain at once and full 2 degrees later, since
        // light aircraft usually break within a degree or two of the warning.
        const float depth = std::clamp((s.aoaDeg - warnAoa) / 2.0f, 0.0f, 1.0f);
        const float shake = 0.75f + 0.25f * std::sin(stallClock_ * 6.2832f * 6.0f);
        return {(0.60f + 0.40f * depth) * shake, 0.40f + 0.30f * depth};
    }

    float random01() {
        rng_ = rng_ * 1664525u + 1013904223u;
        return float(rng_ >> 8) / 16777216.0f;
    }

    Gains gain_;
    float clock_ = 0;
    bool  haveGear_ = false, gearMoving_ = false;
    float lastGear_[kGear] = {}, moveHold_[kGear] = {}, airTime_[kGear] = {};
    float recentSink_ = 0;
    float thumpLeft_ = 0, thumpLevel_ = 0;
    float bumpLeft_ = 0, bump_ = 0;
    float stallHold_ = 0, stallAoa_ = 0, stallClock_ = 0;
    static constexpr float kCatch = 0.9f;
    bool  ranUp_ = false;
    float catchLeft_ = 0, firePhase_ = 0, humTime_ = 0;
    float groundTime_ = 0, liftTime_ = 0, takeoffTime_ = 1e6f;
    uint32_t rng_ = 12345;
};

} // namespace padrumble
