# PadRumble

Xbox controller vibration for X-Plane 12 on Windows.

| Effect | What you feel |
|---|---|
| Stall | Stick shaker pulsing on aircraft fitted with one; otherwise a buffet that deepens with the stall |
| Touchdown | A thump per wheel, stronger the harder you land |
| Ground roll | A texture that follows speed and surface: paved, grass, dirt, gravel, snow |
| Landing gear | A low rumble while it moves and a thunk when it locks |
| Cessna engine | Chugging on start, a kick as it catches, a shudder on shutdown, an optional faint hum |
| Cessna flaps | A soft buzz while the motor runs |

The Cessna effects work in the default Cessna 172s and the Airfoillabs C172 NG Analog.
Each effect has its own strength slider and on/off switch.

## Install

Download the zip from [Releases](https://github.com/engnesto/Pad-Rumble/releases) and
follow [INSTALL.md](INSTALL.md), which also covers settings and troubleshooting.

## Limits

- Windows only, using XInput. The first connected controller is used.
- The motors in the Xbox triggers are not used.
- Add-on aircraft with their own stall or gear systems may not trigger every effect.

## Build

Needs CMake and the Visual Studio 2022 C++ build tools. The X-Plane SDK files are included.

    cmake -S . -B build -G "Visual Studio 17 2022" -A x64
    cmake --build build --config Release
    ctest --test-dir build -C Release

The plugin is written to `dist/PadRumble`.

## License

PadRumble is released under the [MIT License](LICENSE). The files in `sdk/` have their
own license, see below.

## Credits

`sdk/` contains the X-Plane SDK by Sandy Barbour and Ben Supnik, under the terms in
[sdk/license.txt](sdk/license.txt). This project is not affiliated with Laminar
Research, Airfoillabs or Microsoft.
