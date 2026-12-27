// PadRumble: Xbox controller vibration for X-Plane 12.
#include "pad.h"
#include "effects.h"
#include "settings.h"
#include "settings_window.h"
#include "XPLMDataAccess.h"
#include "XPLMMenus.h"
#include "XPLMPlanes.h"
#include "XPLMPlugin.h"
#include "XPLMProcessing.h"
#include "XPLMUtilities.h"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

using namespace padrumble;

namespace {

Pad pad;
Effects effects;
Settings settings;
SettingsWindow window;
std::string settingsPath;
float saveIn = -1;           // seconds until changed settings are written, <0 = nothing to save
float testLeft = 0;
bool  cessna = false, airfoillabs = false;
bool  wasFlaps = false, engineUp = false;
float searchIn = 0, lastFlap = 0, flapHold = 0;
float airTime = 0, landingLeft = 0, landingPeak = 0;   // touchdown log line
float stallPeak = 0;         // strongest heavy-motor level sent since the warning began
bool  wasStalling = false, wasConnected = false;
XPLMMenuID menu = nullptr;
int   menuItem = -1, enabledItem = -1;

XPLMDataRef drPaused, drReplay, drCrashed, drOnGround, drShaker, drRetract, drStall, drAoa, drWarnAoa,
            drGs, drVs, drSurface, drWheels, drGear, drRpm, drFlap;
XPLMDataRef drAflRpm = nullptr, drAflFlap = nullptr;

void log(const std::string& s) { XPLMDebugString(("[PadRumble] " + s + "\n").c_str()); }

XPLMDataRef find(const char* name) {
    XPLMDataRef r = XPLMFindDataRef(name);
    if (!r) log(std::string("missing dataref: ") + name);
    return r;
}
int   geti(XPLMDataRef r) { return r ? XPLMGetDatai(r) : 0; }
float getf(XPLMDataRef r) { return r ? XPLMGetDataf(r) : 0.0f; }

SimState readSim() {
    SimState s;
    s.active        = !geti(drPaused) && !geti(drReplay) && !geti(drCrashed);
    s.onGround      = geti(drOnGround) != 0;
    s.hasShaker     = geti(drShaker) != 0;
    s.retractable   = geti(drRetract) != 0;
    s.stallWarning  = geti(drStall) != 0;
    s.aoaDeg        = getf(drAoa);
    s.warnAoaDeg    = getf(drWarnAoa);
    s.groundspeed   = getf(drGs);
    s.verticalSpeed = getf(drVs);
    s.surface       = geti(drSurface);
    int wheels[kGear] = {};
    if (drWheels) XPLMGetDatavi(drWheels, wheels, 0, kGear);
    for (int i = 0; i < kGear; ++i) s.wheelOnGround[i] = wheels[i] != 0;
    if (drGear) XPLMGetDatavf(drGear, s.gearDeploy, 0, kGear);
    return s;
}

// Reads any numeric dataref; for arrays, the largest magnitude of the first 8.
float readAny(XPLMDataRef r) {
    const int t = XPLMGetDataRefTypes(r);
    if (t & xplmType_Float)  return XPLMGetDataf(r);
    if (t & xplmType_Double) return float(XPLMGetDatad(r));
    if (t & xplmType_Int)    return float(XPLMGetDatai(r));
    float best = 0;
    if (t & xplmType_FloatArray) {
        float v[8] = {};
        XPLMGetDatavf(r, v, 0, 8);
        for (float x : v) if (std::fabs(x) > std::fabs(best)) best = x;
    } else if (t & xplmType_IntArray) {
        int v[8] = {};
        XPLMGetDatavi(r, v, 0, 8);
        for (int x : v) if (std::fabs(float(x)) > std::fabs(best)) best = float(x);
    }
    return best;
}

// The Airfoillabs plugin publishes its values some time after the aircraft
// loads, so keep looking and use the standard X-Plane values until then.
void findAirfoillabs(float elapsed) {
    if (!airfoillabs || (drAflRpm && drAflFlap) || (searchIn -= elapsed) > 0) return;
    searchIn = 2.0f;
    const auto look = [](XPLMDataRef& r, const char* name) {
        if (r || !(r = XPLMFindDataRef(name))) return;
        char line[160];
        snprintf(line, sizeof line, "using %s, type %d, value %.3f", name, XPLMGetDataRefTypes(r), readAny(r));
        log(line);
    };
    look(drAflRpm, "C172/engine/flightmodelEngRpm");
    look(drAflFlap, "C172/sound/deltaFlap");
}

void readCessna(SimState& s, float elapsed) {
    s.cessna = cessna;
    if (!cessna) return;
    findAirfoillabs(elapsed);

    float stock = 0;
    if (drRpm) XPLMGetDatavf(drRpm, &stock, 0, 1);
    // When loading with the engine running, the standard value can still read 0
    // for a while; the Airfoillabs one is already right.
    s.rpm = drAflRpm ? readAny(drAflRpm) : stock;

    const float flap = getf(drFlap);
    if (std::fabs(flap - lastFlap) > 1e-5f) flapHold = 0.15f;
    else flapHold = std::max(0.0f, flapHold - elapsed);
    lastFlap = flap;
    s.flapsMoving = drAflFlap ? std::fabs(readAny(drAflFlap)) > 1e-5f : flapHold > 0;

    if (s.flapsMoving != wasFlaps) {
        wasFlaps = s.flapsMoving;
        log(wasFlaps ? "flaps moving" : "flaps stopped");
    }
    if (engineUp ? s.rpm < 40 : s.rpm > 450) {
        engineUp = !engineUp;
        char line[128];
        snprintf(line, sizeof line, "engine %s, rpm %.0f (standard value %.0f)",
                 engineUp ? "started" : "stopped", s.rpm, stock);
        log(line);
    }
}

void saveSettings() {
    saveIn = -1;
    if (!settings.save(settingsPath)) log("could not write " + settingsPath);
}

// Waits for a pause in the edits, so dragging a slider does not write every frame.
void settingsChanged() { saveIn = 1.0f; }

float onFrame(float elapsed, float, int, void*) {
    if (saveIn >= 0 && (saveIn -= elapsed) < 0) saveSettings();
    if (pad.connected() != wasConnected) {
        wasConnected = !wasConnected;
        log(wasConnected ? "controller connected" : "controller lost");
    }

    if (testLeft > 0) {
        testLeft -= elapsed;
        pad.set(testLeft > 1 ? 0.7f : 0.0f, testLeft > 1 ? 0.0f : 0.7f);
        return -1;
    }
    pad.setBreak(uint32_t(settings.breakMs));
    SimState s = readSim();
    readCessna(s, elapsed);
    const bool stalling = s.stallWarning && !s.onGround;
    if (stalling != wasStalling) {
        wasStalling = stalling;
        char line[160];
        if (stalling)
            snprintf(line, sizeof line, "stall warning on, AoA %.1f (warning angle %.1f), shaker fitted: %s",
                     s.aoaDeg, s.warnAoaDeg, s.hasShaker ? "yes" : "no");
        else
            snprintf(line, sizeof line, "stall warning off, AoA %.1f, strongest shake sent %.0f%%",
                     s.aoaDeg, stallPeak * 100);
        log(line);
        stallPeak = 0;
    }
    const Motors m = effects.update(s, elapsed, settings.gains());
    pad.set(settings.enabled ? m.heavy : 0, settings.enabled ? m.light : 0);
    if (s.active) {
        if (s.onGround && airTime > 5) { landingLeft = 0.5f; landingPeak = 0; }
        airTime = s.onGround ? 0 : airTime + elapsed;
    }
    if (landingLeft > 0) {
        if (settings.enabled) landingPeak = std::max(landingPeak, m.heavy);
        if ((landingLeft -= elapsed) <= 0) {
            char line[160];
            snprintf(line, sizeof line, "touchdown, strongest shake sent %.0f%%, controller %s, %u writes so far, slowest %u ms",
                     landingPeak * 100, pad.connected() ? "connected" : "missing", pad.writes(), pad.takeSlowest());
            log(line);
        }
    }
    if (stalling && settings.enabled) stallPeak = std::max(stallPeak, m.heavy);
    return -1;   // every frame
}

void onMenu(void*, void* item) {
    if (reinterpret_cast<intptr_t>(item) == 1) {
        settings.enabled = !settings.enabled;
        settingsChanged();
        XPLMCheckMenuItem(menu, enabledItem, settings.enabled ? xplm_Menu_Checked : xplm_Menu_Unchecked);
    } else if (reinterpret_cast<intptr_t>(item) == 3) {
        window.show(settings, settingsChanged);
    } else {
        testLeft = 2.0f;
    }
}

} // namespace

PLUGIN_API int XPluginStart(char* name, char* sig, char* desc) {
    strcpy_s(name, 256, "PadRumble");
    strcpy_s(sig, 256, "local.padrumble");
    strcpy_s(desc, 256, "Xbox controller vibration for stall, touchdown, ground roll, gear and Cessna engine.");
    XPLMEnableFeature("XPLM_USE_NATIVE_PATHS", 1);

    char prefs[1024] = {};
    XPLMGetPrefsPath(prefs);     // full path of X-Plane's own preferences file
    settingsPath = prefs;
    settingsPath = settingsPath.substr(0, settingsPath.find_last_of("/\\") + 1) + "PadRumble.ini";
    settings.load(settingsPath);

    drPaused   = find("sim/time/paused");
    drReplay   = find("sim/time/is_in_replay");
    drCrashed  = find("sim/flightmodel2/misc/has_crashed");
    drOnGround = find("sim/flightmodel/failures/onground_any");
    drShaker   = find("sim/aircraft/forcefeedback/acf_ff_stickshaker");
    drRetract  = find("sim/aircraft/gear/acf_gear_retract");
    drStall    = find("sim/cockpit2/annunciators/stall_warning");
    drAoa      = find("sim/flightmodel2/misc/AoA_angle_degrees");
    drWarnAoa  = find("sim/aircraft/overflow/acf_stall_warn_alpha");
    drGs       = find("sim/flightmodel/position/groundspeed");
    drVs       = find("sim/flightmodel/position/local_vy");
    drSurface  = find("sim/flightmodel/ground/surface_texture_type");
    drWheels   = find("sim/flightmodel2/gear/on_ground");
    drGear     = find("sim/flightmodel2/gear/deploy_ratio");
    drRpm      = find("sim/cockpit2/engine/indicators/engine_speed_rpm");
    drFlap     = find("sim/cockpit2/controls/flap_system_deploy_ratio");

    menuItem = XPLMAppendMenuItem(XPLMFindPluginsMenu(), "PadRumble", nullptr, 1);
    menu = XPLMCreateMenu("PadRumble", XPLMFindPluginsMenu(), menuItem, onMenu, nullptr);
    enabledItem = XPLMAppendMenuItem(menu, "Vibration enabled", reinterpret_cast<void*>(intptr_t(1)), 1);
    XPLMCheckMenuItem(menu, enabledItem, settings.enabled ? xplm_Menu_Checked : xplm_Menu_Unchecked);
    XPLMAppendMenuItem(menu, "Settings...", reinterpret_cast<void*>(intptr_t(3)), 1);
    XPLMAppendMenuItem(menu, "Test vibration", reinterpret_cast<void*>(intptr_t(2)), 1);
    log("started");
    return 1;
}

PLUGIN_API void XPluginStop() {
    window.destroy();
    XPLMDestroyMenu(menu);
}

PLUGIN_API int XPluginEnable() {
    effects.reset();
    pad.start();
    XPLMRegisterFlightLoopCallback(onFrame, -1, nullptr);
    return 1;
}

PLUGIN_API void XPluginDisable() {
    XPLMUnregisterFlightLoopCallback(onFrame, nullptr);
    pad.stop();
    if (saveIn >= 0) saveSettings();
}

PLUGIN_API void XPluginReceiveMessage(XPLMPluginID, int msg, void* param) {
    if (msg == XPLM_MSG_AIRPORT_LOADED) effects.reset();
    if (msg == XPLM_MSG_PLANE_LOADED && reinterpret_cast<intptr_t>(param) == XPLM_USER_AIRCRAFT) {
        effects.reset();
        char file[256] = {}, path[1024] = {};
        XPLMGetNthAircraftModel(XPLM_USER_AIRCRAFT, file, path);
        log(std::string("aircraft: ") + file);
        airfoillabs = strstr(file, "C172_NG") != nullptr;
        cessna = airfoillabs || strstr(file, "Cessna_172SP") != nullptr;
        drAflRpm = drAflFlap = nullptr;
        searchIn = 2.0f;
        wasFlaps = engineUp = false;
        airTime = landingLeft = 0;
    }
}

BOOL APIENTRY DllMain(HMODULE, DWORD, LPVOID) { return TRUE; }
