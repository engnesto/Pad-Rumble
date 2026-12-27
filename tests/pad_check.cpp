// Hands-on check of the real controller code, without X-Plane: a long hum, then
// strong pulses. Usage: pad_check [hum seconds]
#include "pad.h"
#include <cstdio>
#include <cstdlib>
using namespace padrumble;

static Pad pad;
static void hold(float heavy, float light, int ms) {
    for (int t = 0; t < ms; t += 20) { pad.set(heavy, light); Sleep(20); }
}
static void group(int n) {
    for (int i = 0; i < n; ++i) { Beep(880, 150); hold(0, 0.15f, 120); }
    hold(0, 0.15f, 500);
    for (int i = 0; i < n; ++i) { hold(0.9f, 0.6f, 450); hold(0, 0.15f, 450); }
    printf("group %d sent, %u writes, connected: %d\n", n, pad.writes(), pad.connected());
    fflush(stdout);
}

int main(int argc, char** argv) {
    const int seconds = argc > 1 ? atoi(argv[1]) : 180;
    pad.start();
    Sleep(500);
    if (!pad.connected()) { printf("no controller found\n"); return 1; }
    group(1);
    printf("hum for %d s\n", seconds); fflush(stdout);
    for (int i = 0; i < seconds; ++i) hold(0, i % 2 ? 0.15f : 0.175f, 1000);
    group(2);
    pad.stop();
    printf("motors stopped\n");
}
