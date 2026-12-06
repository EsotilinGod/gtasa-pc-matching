# GTA SA Port 1.0 — native Android arm64

A native Android port of the PC **GTA San Andreas 1.0** decompilation. The APK
contains **no game assets**: you supply your own PC GTA San Andreas 1.0 folder,
and the port runs that data on arm64 Android.

This is the **1.0 release**. It runs the game, plays sound, supports a
PlayStation-style touch pad and physical controllers, and loads loose-file
mods. It is also a hobby port with rough edges, and this description is
deliberately honest about them.

---

## This is a vibecoded port

**Yes, it is vibecoded.** The Android layer, launcher, PlayStation touch
overlay, build scripts, modloader glue, and much of the debugging were written
with heavy AI assistance: describe the goal, generate code, build it in CI,
read the errors, iterate. It is not a hand-polished commercial emulator.

Expect rough edges. Back up your saves. There is no warranty and no promise
that a future build will keep a save or a mod working. If that is not
acceptable, use the original PC game under a Windows emulator instead.

The goal of 1.0 is simple: **it runs, it is usable, and it is documented** —
including what does not work.

---

## What works

- **Native arm64 game.** The PC decompilation is compiled for arm64 Android
  with the port's platform layer and an **OpenGL ES 2** renderer. No x86
  emulation, no Windows compatibility layer.
- **The whole game loop.** Menus, loading, the story, vehicles, weapons,
  missions, cutscenes, saves and the map run from your own PC data.
- **Sound.** OpenAL Soft on OpenSL ES, with vendored `libogg`/`libvorbis`, so
  cutscene speech, radio stations and other Ogg streams decode. The launcher's
  **Sound** switch can run the audio engine on a silent null backend if a
  device's output misbehaves.
- **PlayStation-style touch pad.** A virtual SDL game controller is attached at
  start, so the game runs in console/joypad mode even with no physical
  controller. The overlay draws the DualShock face diamond, shoulder bars,
  Start/Select and L3/R3. The left stick moves, the right stick turns the
  camera, and the face buttons use the console mapping.
- **Physical controllers.** A paired Bluetooth or USB controller is merged into
  the same pad 0, and the game's own Controller Setup menu works.
- **Modloader files.** `GTA-SA/modloader/` supports one folder per PC mod:
  loose `.dff`, `.txd`, `.col`, `.ipl`, `.ifp` and `.rrr` files are packed into
  `models/modloader.img` and read before `gta3.img`; other files the game opens
  by name (`.cfg`, `.dat`, `.ide`, sound banks, ...) are taken from the mod.
- **Launcher.** Resolution, fullscreen, OpenGL ES 2 driver, sound, on-screen
  controls, button size, opacity and look sensitivity are configurable.
- **Its own icon.** The APK installs with a real launcher icon (legacy, round
  and adaptive), generated from `port/android/icon/ic_launcher.png` by
  `port/android/tools/make-icon.py`.
- **Diagnostics.** `GTA-SA/port.log` mirrors stdout/stderr, and the launcher's
  **Copy log** button copies the end of it, so a freeze can be reported without
  adb.
- **No game assets in the APK.** The APK is the engine and the Android shell
  only.

---

## What does not work

- **No `.asi` or CLEO support.** An `.asi` is a compiled 32-bit x86 Windows
  DLL; a CLEO `.cs` file is bytecode for the Windows CLEO interpreter. They
  expect `gta_sa.exe` at its original addresses, Win32 APIs, and hardcoded
  hooks into the PC binary. This port is a different arm64 binary with no
  Windows API, and Android cannot load x86 PE code. Even an x86 emulator would
  not help, because the mod would hook addresses that do not exist here.
- **No whole-`gta3.img` replacement mods.**
- **No Vulkan renderer.** OpenGL ES 2 only.
- **No online multiplayer.** No SAMP, MTA or similar.
- **Some PC mods still break.** A mod that depends on an `.asi`, a CLEO script,
  a custom executable hook, or an unsupported data format will not work even
  if its files are copied.
- **Touch layout is tuned for landscape phones.** It adapts to the screen, but
  very small or unusual displays may feel cramped.

If you need a specific `.asi` mod's feature, send the file, name or link. If it
is open-source or simple enough to describe, the feature can be rebuilt
natively for arm64. That is per-mod work, not a generic ASI loader.

---

## Install

1. Install `GTA-SA-Port-1.0.apk` on an **arm64-v8a** phone running **Android
   7.0 (API 24) or newer**.
2. Copy your own **PC GTA San Andreas 1.0** folder to:

   ```
   /storage/emulated/0/GTA-SA/
   ```

   It must contain at least `models/`, `data/`, `audio/`, `anim/`, `text/` and
   `movies/`, with `models/gta3.img` and `data/gta.dat` present.
3. Open **GTA SA Port**, grant **All files access** when asked, and tap
   **PLAY**.
4. The launcher shows the installed build. For this release it is
   `Build 1.0 (12)`. In the game the pad shows a green `PS PAD 1.0` tag in the
   bottom-left corner.

Saves and `gta_sa.set` live in the app's private files folder, so updating the
APK keeps them.

---

## Controls

The default mapping is the game's console mapping. The overlay shows
PlayStation symbols; the game's own Controller Setup menu can rebind them.

| Pad control | On foot | In a vehicle |
|---|---|---|
| Left stick | Move (analog walk to sprint) | Steer |
| Right stick | Turn the camera | Turn the camera |
| Cross | Fire | Accelerate |
| Square | Sprint | Brake / reverse |
| Triangle | Jump | Handbrake |
| Circle | Enter / exit a vehicle | Exit the vehicle |
| L1 | Answer phone / alternate fire | Alternate fire |
| R1 | Aim / lock target | Handbrake |
| L2 | Cycle weapon left | Look left |
| R2 | Cycle weapon right | Look right |
| L3 | Duck | Horn |
| R3 | Look behind | — |
| Select | Change camera | Change camera |
| Start | Pause | Pause |

In the PC front-end the overlay sends the arrow keys, Enter and Escape that the
menus already understand. The right stick is hidden there.

---

## Mods

Put PC mods in `GTA-SA/modloader/`, one folder per mod:

```
GTA-SA/modloader/My car mod/infernus.dff
GTA-SA/modloader/My car mod/infernus.txd
GTA-SA/modloader/Handling/data/handling.cfg
```

Loose models and textures are packed into `models/modloader.img`, which is read
before `gta3.img`; other files the game opens by name are taken from the mod.
When two mods replace the same file, the one later in the folder's name order
wins. Extract `.zip`/`.rar`/`.7z` mods first, and restart the game after
changing mods.

A mod that ships a whole replacement `gta3.img` is skipped. `.asi` and CLEO
plugins are not loaded; see above.

---

## Launcher settings

| Setting | What it does |
|---|---|
| Game folder | Where the PC game files live. Default `/storage/emulated/0/GTA-SA`. |
| Resolution | Native or a standard PC/phone size. Native is the default. |
| Fullscreen | Hide the system bars and use the whole display. |
| Driver | OpenGL ES 2 (system driver). Vulkan is not compiled in. |
| Sound | On: OpenAL/OpenSL ES output. Off: silent null backend, for devices whose audio output freezes. |
| On-screen controls | Show or hide the touch pad. |
| Button size | 70% to 140%. |
| Opacity | 20% to 100%. |
| Look sensitivity | 30% to 250%. |

---

## Logs and bug reports

`GTA-SA/port.log` mirrors the game's stdout/stderr. The launcher's **Copy log**
button copies the last part of it. If the game freezes, send the log with:

- the launcher build line (`Build 1.0 (12)`);
- phone model and Android version;
- what you were doing;
- whether a mod was installed.

The log usually says whether the touch pad attached, which audio backend was
chosen, and what the game was doing when it stopped.

---

## Release history

| Version | Highlights |
|---|---|
| **1.0** | PlayStation pad, vehicle camera fix, app icon, 1.0 packaging, public release |
| 0.9-build9 | First PlayStation layout; trigger-release camera fix; right stick hidden in the front-end |
| 0.8-build8 | Real Vorbis decoder; audio waits with a timeout; `port.log` |
| 0.7-build7 | Always-on virtual joypad; right-stick camera; OpenAL sound |
| 0.6-build6 | Modloader loose files/IMG; ghost-walk fix; input hardening |
| 0.5-build5 | Camera shake fix; look sensitivity; pad that follows the game |
| 0.4-build4 | Launcher; touch controls; settings |
| 0.3-build3 | Game links and runs; GL ES 2 renderer; game-folder gate |
| 0.2-build2 | SDL2 Android backend |
| 0.1-build1 | APK pipeline, window, GL context |

The full notes, including the technical details of each fix, are in
`port/android/README.md`.

---

## Requirements

- **arm64-v8a** phone (no armeabi-v7a or x86 build).
- **Android 7.0+ (API 24), target API 34.**
- **OpenGL ES 2** system driver.
- Your own **PC GTA San Andreas 1.0** files.
- Enough free storage for the game data, and enough RAM to load it. Close
  other apps if Android kills the game during loading.

Performance depends on the phone, resolution and driver. Lower the resolution
or turn off fullscreen if the game struggles.

---

## Credits and legal

- The game code comes from the PC **GTA San Andreas 1.0 matching
  decompilation** project. This port adds the Android platform layer, renderer
  glue, launcher, touch overlay and build system.
- **SDL2**, **OpenAL Soft**, **libogg** and **libvorbis** are used under their
  own licences.
- **You must own a copy of PC GTA San Andreas 1.0.** The APK contains no game
  assets, models, audio, text or maps.
- This project is not affiliated with Rockstar Games or Take-Two Interactive.
  GTA, Grand Theft Auto and San Andreas are trademarks of their owners.
- The port is provided as-is, with no warranty. Use it at your own risk.

---

**The short version:** a vibecoded, native arm64 Android port of the PC GTA San
Andreas 1.0 decompilation. It runs the game, plays sound, supports a
PlayStation-style touch pad and physical controllers, and loads loose-file
mods. It does **not** run `.asi` or CLEO plugins, and it is not a commercial
product. Back up your saves, read the limitations, and have fun.
