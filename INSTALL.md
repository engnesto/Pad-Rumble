# Install and use PadRumble

`<X-Plane 12>` below means your X-Plane 12 folder.

## Install or update

1. Close X-Plane.
2. Build the plugin (see [README.md](README.md)), then copy the whole folder
   `dist/PadRumble` into `<X-Plane 12>/Resources/plugins`. When updating, replace
   the existing file.
3. Check that the file ended up exactly here:
   `<X-Plane 12>/Resources/plugins/PadRumble/win_x64/PadRumble.xpl`
4. Turn the controller on, then start X-Plane.

Load any flight and choose Plugins > PadRumble > Test vibration. You should feel
one second of heavy rumble, then one second of light buzz.

## Settings

Choose Plugins > PadRumble > Settings.

- **Overall strength** scales every effect.
- Each effect has a checkbox to switch it on or off, and a slider from 0% to 200%.
  100% is the default. Strong effects are already near the motors' limit, so going
  above 100% changes them less than the subtle ones.
- **Reset to defaults** puts everything back to 100% and on.

Changes apply at once and are remembered in
`<X-Plane 12>/Output/preferences/PadRumble.ini`.

Plugins > PadRumble > Vibration enabled switches everything off or on.
Vibration also stops while the sim is paused or in replay, and after a crash.

## Troubleshooting

- **No PadRumble in the Plugins menu:** check the path in install step 3.
- **Menu is there but no vibration:** press the Xbox button until its light is
  solid, wait a few seconds and run Test vibration again. Then check that
  Vibration enabled is ticked and Overall strength is above 0%.
- **A faint effect disappears at low strength:** the motors do not turn below a
  certain power. Raise that slider.
- **Anything else:** open `<X-Plane 12>/Log.txt` and look for lines with
  `[PadRumble]`. X-Plane overwrites this file at each start, so copy it first.

## Uninstall

Close X-Plane, then delete `<X-Plane 12>/Resources/plugins/PadRumble` and
`<X-Plane 12>/Output/preferences/PadRumble.ini`.
