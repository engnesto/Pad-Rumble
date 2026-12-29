#include "effects.h"
#include "breather.h"
#include <cstdio>
using namespace padrumble;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)
static const float DT = 1 / 40.0f;

static Motors peak(Effects& e, const SimState& s, float secs, const Gains& g = Gains()) {
    Motors p;
    for (float t = 0; t < secs; t += DT) {
        Motors m = e.update(s, DT, g);
        p.heavy = std::max(p.heavy, m.heavy); p.light = std::max(p.light, m.light);
    }
    return p;
}
static void wheels(SimState& s, bool on) { s.onGround = on; for (int i = 0; i < 3; ++i) s.wheelOnGround[i] = on; }
static SimState flying() { SimState s; s.groundspeed = 30; for (int i = 0; i < 3; ++i) s.gearDeploy[i] = 1; return s; }

static float land(float sink) {
    Effects e; SimState s = flying(); s.verticalSpeed = -sink;
    CHECK(peak(e, s, 5).heavy == 0);
    wheels(s, true); s.verticalSpeed = 0; s.groundspeed = 0;
    float p = peak(e, s, 1).heavy;
    CHECK(peak(e, s, 1).heavy == 0);            // thump ends
    return p;
}

int main() {
    { Effects e; SimState s = flying(); wheels(s, true); s.groundspeed = 0;
      CHECK(peak(e, s, 5).heavy == 0); }         // parked, incl. spawn: silent
    { float soft = land(0.4f), hard = land(3.0f);
      CHECK(soft > 0.3f && soft < 0.5f); CHECK(hard > 0.95f); }
    { Effects e; SimState s = flying(); peak(e, s, 3); s.stallWarning = true; s.aoaDeg = 14;
s.warnAoaDeg = 14;
      Motors onset = peak(e, s, 0.5f); CHECK(onset.heavy > 0.55f && onset.light >= 0.4f);  // felt at once
      s.aoaDeg = 16; CHECK(peak(e, s, 1).heavy > 0.95f);
      s.stallWarning = false; s.aoaDeg = 22; peak(e, s, 1);
      CHECK(peak(e, s, 1).heavy > 0.95f);                       // warning lost, still stalled
      s.aoaDeg = 13; peak(e, s, 0.4f); CHECK(peak(e, s, 1).heavy == 0);   // recovered
      s.aoaDeg = 15; CHECK(peak(e, s, 1).heavy == 0);           // needs a new warning
      s.warnAoaDeg = 0; s.stallWarning = true; CHECK(peak(e, s, 1).heavy > 0.55f);  // angle unknown
      wheels(s, true); s.groundspeed = 0; peak(e, s, 1); CHECK(peak(e, s, 1).heavy == 0); }
    { Effects e; SimState s = flying(); s.hasShaker = true; peak(e, s, 3); s.stallWarning = true;
      int flips = 0; bool was = false;
      for (float t = 0; t < 1; t += DT) { bool on = e.update(s, DT).heavy > 0.9f; flips += on != was; was = on; }
      CHECK(flips >= 10 && flips <= 18); }       // pulses, about 7 per second
    { Effects e; SimState s = flying(); s.retractable = true; peak(e, s, 3);
      float mid = 0, lock = 0;
      for (float g = 1; g > 0.01f; g -= 0.005f) { for (int i = 0; i < 3; ++i) s.gearDeploy[i] = g; mid = std::max(mid, e.update(s, DT).heavy); }
      for (int i = 0; i < 3; ++i) s.gearDeploy[i] = 0;
      lock = peak(e, s, 0.2f).heavy;
      CHECK(mid > 0.25f && mid < 0.35f); CHECK(lock > 0.7f); CHECK(peak(e, s, 1).heavy == 0); }
    { Effects e; SimState s = flying(); peak(e, s, 3);  // fixed gear never rumbles
      s.gearDeploy[0] = 0.5f; CHECK(peak(e, s, 1).heavy == 0); }
    { SimState s = flying(); wheels(s, true); Effects a, b;
      s.surface = 3; Motors tar = peak(a, s, 4); s.surface = 4; Motors grass = peak(b, s, 4);
      CHECK(tar.light > 0.1f); CHECK(grass.heavy > 2 * tar.heavy);
      s.active = false; Motors m = peak(b, s, 1); CHECK(m.heavy == 0 && m.light == 0); } // paused
    { Effects e; SimState s = flying(); wheels(s, true); s.groundspeed = 0; s.cessna = true;
      CHECK(peak(e, s, 3).heavy == 0);           // cold and dark
      s.rpm = 150; Motors crank = peak(e, s, 1); CHECK(crank.heavy > 0.5f && crank.heavy < 0.7f);
      s.rpm = 700; CHECK(peak(e, s, 0.5f).heavy > 0.7f);      // catches
      peak(e, s, 1); Motors idle = peak(e, s, 2);
      CHECK(idle.heavy == 0 && idle.light > 0.08f && idle.light < 0.2f);
      Gains quiet; quiet.v[kHum] = 0; CHECK(peak(e, s, 1, quiet).light == 0);
      s.flapsMoving = true; CHECK(peak(e, s, 1).light > 0.2f); s.flapsMoving = false;
      float down = 0; for (; s.rpm > 45; s.rpm -= 10) down = std::max(down, e.update(s, DT).heavy);
      CHECK(down > 0.5f);
      s.rpm = 0; CHECK(peak(e, s, 0.3f).heavy > 0.55f); CHECK(peak(e, s, 1).heavy == 0); }
    { Effects e; SimState s = flying(); s.cessna = true; s.rpm = 2400;   // loaded in flight
      CHECK(peak(e, s, 5).heavy == 0); }
    { Effects e; SimState s = flying(); s.rpm = 300; CHECK(peak(e, s, 4).heavy == 0); } // other aircraft
    { Settings a; CHECK(a.gains().v[kStall] == 1.0f);          // defaults keep the tuned feel
      a.enabled = false; a.master = 50; a.on[kHum] = false; a.percent[kGearFx] = 150;
      CHECK(a.gains().v[kGearFx] == 0.75f && a.gains().v[kHum] == 0);
      const char* path = "test_settings.ini";
      CHECK(a.save(path)); Settings b; b.load(path);
      CHECK(!b.enabled && b.master == 50 && !b.on[kHum] && b.percent[kGearFx] == 150 && b.on[kStall]);
      FILE* f = nullptr; fopen_s(&f, path, "w"); fputs("junk\nmaster=9999\nstall=1\nroll=1 -5\n", f); fclose(f);
      Settings c; c.load(path); CHECK(c.master == kMaxPercent && c.percent[kStall] == 100 && c.percent[kRoll] == 0);
      remove(path); Settings d; d.load(path); CHECK(d.master == 100); }
    { Gains off; for (float& v : off.v) v = 0;                 // every effect obeys its switch
      Effects e; SimState s = flying(); s.cessna = true; s.retractable = true; s.rpm = 700; s.verticalSpeed = -3;
      Motors p = peak(e, s, 3, off); s.stallWarning = true; s.flapsMoving = true; s.gearDeploy[0] = 0.5f;
      Motors q = peak(e, s, 1, off); wheels(s, true); s.rpm = 200; Motors r = peak(e, s, 1, off); s.rpm = 0;
      Motors t = peak(e, s, 1, off);
      CHECK(p.heavy + p.light + q.heavy + q.light + r.heavy + r.light + t.heavy + t.light == 0); }
    { Gains twice; for (float& v : twice.v) v = 2;             // never above full power
      Effects e; SimState s = flying(); s.hasShaker = true; peak(e, s, 3); s.stallWarning = true;
      CHECK(peak(e, s, 1, twice).heavy == 1.0f); }
    { Effects e; SimState s = flying(); s.cessna = true; s.rpm = 2300; Gains g; g.humSeconds = 20;
      CHECK(peak(e, s, 10, g).light > 0.1f); peak(e, s, 12, g);
      CHECK(peak(e, s, 60, g).light == 0);                      // hum times out
      wheels(s, true); s.verticalSpeed = -2; CHECK(peak(e, s, 0.2f, g).heavy > 0.7f);   // landing still felt
      s.groundspeed = 0; s.rpm = 0; peak(e, s, 1, g); s.rpm = 700; peak(e, s, 2, g);
      CHECK(peak(e, s, 5, g).light > 0.08f);                    // a new start restarts it
      g.humSeconds = 0; CHECK(peak(e, s, 60, g).light > 0.08f); peak(e, s, 60, g);
      CHECK(peak(e, s, 5, g).light > 0.08f);                    // always on the ground
      g.takeoffSeconds = 20; s.rpm = 2400; s.groundspeed = 30; wheels(s, false);
      CHECK(peak(e, s, 10, g).light > 0.1f); peak(e, s, 11, g);
      CHECK(peak(e, s, 60, g).light == 0);                      // in the air only the takeoff time counts
      s.rpm = 700; s.groundspeed = 0; wheels(s, true); peak(e, s, 1, g);
      for (int i = 0; i < 4000; ++i) CHECK(e.update(s, DT, g).light > 0.08f); }   // landed and stopped: back for good
    { Settings a; a.humSeconds = 0; const char* path = "test_hum.ini"; a.save(path);
      Settings b; b.load(path); CHECK(b.humSeconds == 0);
      a.humSeconds = 120; a.save(path); b.load(path); CHECK(b.humSeconds == 120); remove(path); }
    { Breather b; const uint32_t hum = 9000, hit = 60000u << 16; int breaks = 0; uint64_t quiet = 0, run = 0, longest = 0;
      bool was = false;
      for (uint64_t t = 0; t < 180000; t += 20) {               // three minutes of hum
          const bool off = b.apply(hum, t, 400) == 0;
          breaks += off && !was; was = off; quiet += off ? 20 : 0;
          run = off ? 0 : run + 20; longest = std::max(longest, run); }
      CHECK(breaks == 11); CHECK(longest <= 15020); CHECK(quiet < 5000);
      Breather c; uint64_t t = 0; while (c.apply(hum, t, 400) != 0) t += 20;
      CHECK(c.apply(hit, t + 20, 400) == hit);                       // a landing cuts the break short
      CHECK(c.apply(hum, t + 40, 400) == hum);
      Breather d; for (t = 0; t < 40000; t += 20) CHECK(d.apply(hit, t, 400) == hit); }  // strong never paused
    { Breather b; bool quiet = false;                          // breaks switched off
      for (uint64_t t = 0; t < 60000; t += 20) quiet |= b.apply(9000, t, 0) == 0;
      CHECK(!quiet); }
    { Effects e; SimState s = flying(); wheels(s, true); s.groundspeed = 0; s.cessna = true; s.rpm = 700;
      Gains g; g.humSeconds = 10; g.takeoffSeconds = 10;
      peak(e, s, 20, g); CHECK(peak(e, s, 5, g).light == 0);    // start hum is over
      s.rpm = 2400; s.groundspeed = 30; peak(e, s, 5, g); wheels(s, false);
      for (int i = 0; i < 40; ++i) CHECK(e.update(s, DT, g).light > 0.1f);   // no gap at lift-off
      CHECK(peak(e, s, 4, g).light > 0.1f); peak(e, s, 6, g);
      CHECK(peak(e, s, 20, g).light == 0);                      // takeoff hum is over
      wheels(s, true); s.groundspeed = 0; peak(e, s, 1, g); wheels(s, false);
      peak(e, s, 1, g); CHECK(peak(e, s, 5, g).light == 0);     // a bounce does not restart it
      wheels(s, true); peak(e, s, 5, g); wheels(s, false); g.takeoffSeconds = 0;
      peak(e, s, 1, g); CHECK(peak(e, s, 5, g).light == 0); }   // off
    { Settings a; a.takeoffSeconds = 25; a.breakMs = 10; const char* path = "test_times.ini"; a.save(path);
      Settings b; b.load(path); CHECK(b.takeoffSeconds == 25 && b.breakMs == 10 && b.humSeconds == 10);
      a.breakMs = 400; a.save(path); b.load(path); CHECK(b.breakMs == 200);        // older files are brought into range
      a.breakMs = 0; a.save(path); b.load(path); CHECK(b.breakMs == 10); remove(path); }
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
