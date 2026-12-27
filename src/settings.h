// User settings and their file format. No X-Plane calls, so it can be tested alone.
#pragma once
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>

namespace padrumble {

enum Fx { kStall, kTouchdown, kRoll, kGearFx, kEngine, kHum, kFlaps, kFxCount };

struct FxInfo { const char* key; const char* label; };
constexpr FxInfo kFx[kFxCount] = {
    {"stall",     "Stall and stick shaker"},
    {"touchdown", "Touchdown"},
    {"roll",      "Ground roll"},
    {"gear",      "Landing gear"},
    {"engine",    "Cessna engine start/stop"},
    {"hum",       "Cessna engine hum"},
    {"flaps",     "Cessna flap motor"},
};

constexpr int kMaxPercent = 200;

struct Gains { float v[kFxCount] = {1, 1, 1, 1, 1, 1, 1}; };

struct Settings {
    bool enabled = true;
    int  master = 100;                                        // percent
    bool on[kFxCount] = {true, true, true, true, true, true, true};
    int  percent[kFxCount] = {100, 100, 100, 100, 100, 100, 100};

    Gains gains() const {
        Gains g;
        for (int i = 0; i < kFxCount; ++i)
            g.v[i] = on[i] ? (master / 100.0f) * (percent[i] / 100.0f) : 0.0f;
        return g;
    }

    // Unknown or damaged lines are skipped, leaving the default in place.
    void load(const std::string& path) {
        FILE* f = nullptr;
        if (fopen_s(&f, path.c_str(), "r") != 0 || !f) return;
        char line[128];
        while (fgets(line, sizeof line, f)) {
            char* eq = strchr(line, '=');
            if (!eq) continue;
            *eq = 0;
            int a = 0, b = 0;
            const int n = sscanf_s(eq + 1, "%d %d", &a, &b);
            if (n >= 1 && !strcmp(line, "enabled")) enabled = a != 0;
            if (n >= 1 && !strcmp(line, "master")) master = std::clamp(a, 0, kMaxPercent);
            for (int i = 0; i < kFxCount; ++i)
                if (n == 2 && !strcmp(line, kFx[i].key)) {
                    on[i] = a != 0;
                    percent[i] = std::clamp(b, 0, kMaxPercent);
                }
        }
        fclose(f);
    }

    bool save(const std::string& path) const {
        FILE* f = nullptr;
        if (fopen_s(&f, path.c_str(), "w") != 0 || !f) return false;
        fprintf(f, "enabled=%d\nmaster=%d\n", int(enabled), master);
        for (int i = 0; i < kFxCount; ++i)
            fprintf(f, "%s=%d %d\n", kFx[i].key, int(on[i]), percent[i]);
        return fclose(f) == 0;
    }
};

} // namespace padrumble
