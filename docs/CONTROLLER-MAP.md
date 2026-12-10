# Unified controller calibration

The standard controls are the game's A/B/X/Y, L/R, ZL/ZR, Start/Select,
D-pad, stick clicks and four stick axes. A confirms and B returns.

`controller_map.c` reads SDL once per host update and publishes two snapshots:
the device-reported input for calibration, and the calibrated standard input
for every consumer. It never calls SDL_SetGamepadMapping. The gameplay pad,
action bindings, Relink/Forge navigation and Android dialog bridge consume the
same calibration. Game hooks and per-screen handlers remain unchanged.

When a matching calibration is active, FaceButtons=Label and the host's separate
confirm policy do not reinterpret its output. Their settings rows are disabled.
A profile is keyed by the native device GUID. ControllerMapV2 stores its validated
one-to-one source permutation; the previous experimental ControllerMapping key
is not consumed. Reset restores an identity profile, not the legacy conversion.

Digital buttons, triggers and stick axes are separate source groups. Capturing a
stick cannot select a trigger. Output is suppressed during calibration and until
the device returns to neutral after recording or applying a profile. The editor
keeps the same rows and identifiers throughout recording, preserving selection
and scroll without reconstructing the page.

Checks:

- `test-controller-map`: the real production sampler with an SDL virtual device;
  conflicting legacy settings; game action translation vs host confirmation;
  native dialog mapping; capture/release fence; trigger/stick isolation;
  serialization and permutation validation. Native SDL mappings stay unchanged.
- `test-settings`: profile persistence and rejection of invalid profiles.
- `test-settings-panel`: Select capture vs Back, axis isolation, selection and
  scroll retention, and cyclic list navigation in the real ImGui frame loop.

Device-only checks still require physical input: title/Start, Help, connection,
Hunter Search, Relink and native dialogs. Passing host tests alone does not mark
those device checks complete. Startup logs identify the active profile and the
unchanged native SDL mapping for diagnosis.
