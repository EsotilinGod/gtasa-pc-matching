# Android port

Native Android port of the PC decompilation. The APK contains **no game
assets**: you need your own copy of PC GTA San Andreas 1.0 on the phone.

### Signing

`keystore/debug.keystore` is a fixed sideloading key (alias `gtasa`,
password `gtasaport`). CI signs every APK with it, so a new build installs
over the previous one; Android will not install an update signed with a
different key. It is not a store key.

## Build 9 — a PlayStation pad, and the camera stays behind the car

- **The overlay is a PlayStation pad now.** The face buttons are an even diamond
  with the pad's own symbols and colours: Triangle green at the top, Circle red
  on the right, Cross blue at the bottom and Square pink on the left. L1/L2 and
  R1/R2 are rounded shoulder bars at the top corners, Select and Start sit in the
  middle, and L3/R3 are next to the sticks. The right stick is drawn where a
  DualShock's is and returns to its centre when released. The mapping is
  unchanged: Triangle jumps or pulls the handbrake, Circle enters or exits a
  vehicle, Cross fires or accelerates, Square sprints or brakes, L2/R2 cycle
  weapons on foot and look sideways in a vehicle, R1 aims or handbrakes, L1
  answers the phone or fires the alternate weapon, R3 looks behind.
- **The vehicle camera no longer faces CJ.** The overlay used to release the
  L2/R2 triggers by sending axis value `0`, but an SDL trigger's travel runs
  from -32768 (released) to 32767 (pressed), so `0` is the middle. The game
  reads the middle as a press, and both triggers held at once mean "look
  behind" in a vehicle: the camera jumped to the front of the car and pointed
  back at CJ. Releases now send -32768, the true end of the travel, so the
  camera stays behind the car. On foot nothing changes, because look-behind
  there is R3 rather than the triggers.

## Build 8 — sound that works

- **Real Vorbis.** The build vendors `libogg` and `libvorbis` for arm64, so the
  radio stations and every other Ogg stream decode instead of failing to open.
  The airport cutscene freeze was a missing decoder: the cutscene track manager
  waited forever for a stream that could never open.
- **Audio waits have a ceiling.** The cutscene and stream preload loops now give
  up after five seconds instead of hanging the game, and `port.log` records what
  happened.
- **A log in the game folder.** `GTA-SA/port.log` mirrors stdout/stderr; the
  launcher's **Copy log** action copies it, so a freeze can be reported without
  adb.

## Build 7 — always a controller, and sound

- **The phone is a console now.** At start the port attaches a virtual SDL
  game controller ("Phone Controls") even when no controller is paired, and the
  on-screen pad feeds that controller instead of pretending to be a keyboard
  and mouse. GTA San Andreas therefore runs in its joypad mode from the first
  menu: pad prompts, pad control bindings, pad menus. The left stick moves CJ
  (its travel is analog, from a walk to a sprint), the right stick turns the
  camera, Cross fires or accelerates, Square sprints or brakes, Triangle jumps
  or pulls the handbrake, Circle enters or exits a vehicle, R1 aims, L2/R2
  cycle weapons on foot and look sideways in a vehicle, Start pauses and Select
  changes the camera. In the front-end the overlay sends the arrow keys and
  Enter/Escape the PC menus already use, and the right stick is hidden there.
- **Sound.** The Android build now uses the port's real audio device: PC's
  DirectSound units on a statically linked OpenAL Soft (OpenSL ES output), so
  ambient sound, radio, weapons, speech and music play. The build fetches and
  builds OpenAL Soft for arm64 during CI; nothing is added to the APK from the
  game. Vorbis radio streams stay silent until a Vorbis decoder is added (the
  rest of `audio/` plays).
- **Mods.** `GTA-SA/modloader/` works as in Build 6: one folder per PC mod,
  loose models and textures packed into `models/modloader.img` read before
  `gta3.img`, and every other file the game opens by name taken from the mod.
  `.asi` and CLEO plugins are still x86 Windows code and are not loaded; a mod
  that ships a whole replacement `gta3.img` is still skipped.

## Build 6 — your own mods, and no walking on your own

- **No more ghost walking.** The stick used to send a direction the moment a
  thumb touched down near a screen edge: directions were measured from the
  ring's clamped centre, so the clamp itself looked like a push. Directions
  now count from where the thumb actually landed, nothing is sent until it
  moves, and a dead zone with hysteresis (starts at 34% of the stick, stops at
  22%) keeps a resting or jittering thumb neutral. A new touch, a lost pointer,
  the activity pausing, losing focus or being hidden all release every key, so
  a missed `ACTION_UP` cannot leave CJ walking.
- SDL's Android accelerometer joystick is off (`SDL_HINT_ACCELEROMETER_AS_JOYSTICK=0`);
  a phone tilted in the hand can no longer look like a controller stick. SDL's
  touch-to-mouse events are off too: the pad sends its own mouse counts, and a
  synthetic absolute pointer behind it could fire a weapon or turn the camera.
- **Modloader support.** Put PC mods in `GTA-SA/modloader/`, one folder per mod
  as PC modloader expects:

  ```
  GTA-SA/modloader/My car mod/infernus.dff
  GTA-SA/modloader/My car mod/infernus.txd
  GTA-SA/modloader/Handling/data/handling.cfg
  ```

  On start the port scans the folder before the game opens anything:
  - every loose `.dff`, `.txd`, `.col`, `.ipl`, `.ifp` and `.rrr` is packed
    into `models/modloader.img`, which the streaming code reads **before**
    `gta3.img`, so a model or texture with the same name wins;
  - any other file the game opens by name (`.cfg`, `.dat`, `.ide`, `.ipl`,
    sound banks, ...) is opened from the mod instead, both when the mod mirrors
    the game's folders and when it only has the file name;
  - the archive is cached and only rewritten when a mod file changes, and the
    launcher shows how many files it found.

  Mods that only replace files — cars, skins, weapons, textures, handling and
  other data lines, new `ide`/`ipl` map entries with their files — work this
  way. PC `.asi` and CLEO plugins are x86 Windows code and are not loaded, and a
  mod that ships a whole replacement `gta3.img` is skipped. Archives (`.zip`,
  `.rar`, `.7z`) must be extracted into the modloader folder first. When two
  mods replace the same file, the one later in the folder's name order wins;
  restart the game after adding or changing mods.

## Build 5 — the camera and a pad that follows the game

- The camera no longer shakes. The game centres the mouse every frame
  (`Main.cpp`'s `Idle` calls `RsMouseSetPos`), and on Android SDL has no
  driver-side warp: `SDL_WarpMouseInWindow` came back as an absolute motion
  event, so every frame added the distance from the middle of the screen as a
  mouse delta and the camera got the look movement again, negated, on the next
  frame. `PortWindowWarpMouse` is a no-op on Android now; the pad sends
  relative motion, which is all the game reads.
- Pressing a button no longer turns the camera either: `FIRE` and `AIM` sent
  the button's screen position as an absolute mouse motion, which the game read
  as a large delta. They send relative motion with no movement now.
- Look is scaled from finger pixels to the mouse counts the camera is written
  for (`TouchControlsView.LOOK_SCALE`): at 100% a swipe across the screen turns
  about 110 degrees. The launcher's slider goes from 30% to 250%.
- The pad follows the game through `SDL_AndroidSendMessage` (the port's frame
  loop sends "in a vehicle" and "in a menu"): in a vehicle `JUMP` becomes
  `HORN`, `RUN` becomes `BRAKE` (Space is the handbrake) and `AIM`/`USE` read
  `LOOK`/`EXIT`; in a menu the mouse look and mouse buttons are off, so a drag
  or a stray tap can't click an entry.

## Build 4 — launcher and touch controls

- `GateActivity` is now a launcher: it shows the game folder, resolution,
  fullscreen, graphics driver and touch-control settings, checks the player's
  game files and storage access, and starts the game with **PLAY**. It no
  longer starts the game by itself.
- The settings are written to `launcher.conf` in the app's files folder;
  `main.c` reads it and sets `GTASA_DATA`, `GTASA_PORT_VIDEOMODE`,
  `GTASA_PORT_WINDOWED` and `GTASA_RENDERER` before `gtasa_main()`.
- The resolution list is built from the display's modes (native first) and the
  standard PC sizes. Without a choice the port takes the display's largest
  mode, so the game fills a phone screen instead of 800x600 in a box.
- `GameActivity` extends SDL's activity and adds `TouchControlsView` over the
  surface: a left stick (W/A/S/D and the arrow keys the menus use), a look area
  (relative mouse motion), and buttons for fire, aim, jump, sprint,
  enter/exit, select, camera, weapon change and the pause menu. They send the
  PC game's own keyboard and mouse events, so its control mapping still works.
- Physical keyboards, mice and game controllers still work as before.

## Build 3 — the game

- `port/android/game/CMakeLists.txt` builds the same sources as the Linux port:
  `src/Game` and `src/RenderWare` (minus the platform units), the game's
  third-party libraries (libjpeg 6b, zlib 1.1.3, libpng 1.0.12), the port's
  platform layer (`port/linux/platform`), and RWMBR's GL ES 2 renderer.
- `PLATFORM_LINUX`, `GTA_PORT`, `NONMATCHING`, `NOASM` and `GTA_FIXES`, as on
  Linux; the game's `gnu++98`, `-funsigned-char` and precompiled header are kept.
- Audio, user tracks and movies use the Linux port's null backends for now.
- The render queue's GL ES 2 backend is linked as the only one
  (`RQ_SINGLE_BACKEND`), so there is no symbol-prefixing step.
- `app/src/main/cpp/main.c` is `SDL_main`: it redirects stdout/stderr to
  logcat, sets `GTASA_DATA`/`GTASA_USER_DIR`, and calls `gtasa_main()`
  (`port/linux/platform/osw_linux.cpp`, built for Android).
- The launcher does not start the game without the player's files and storage
  access.

### Game files

Copy the PC game into:

```
/storage/emulated/0/GTA-SA/
    models/   data/   audio/   anim/   text/   movies/   ...
    modloader/   (optional: PC mods, see Build 6)
```

`models/gta3.img` and `data/gta.dat` must exist. On Android 11+ the app asks
for "All files access" so native code can read that folder. Saves and
`gta_sa.set` go to the app's internal files folder, not the game folder. The
launcher's folder field accepts another path if the files live elsewhere.

## Build 2 (superseded)

SDL2 built from source for Android, `SDLActivity`, GL ES 2 context, touch.

## Build 1 (superseded)

NativeActivity + raw EGL. Its crash was a missing `ANativeActivity_onCreate`
export, fixed in `f60f501`.

## Build locally

```sh
export ANDROID_SDK_ROOT=/path/to/android-sdk
export ANDROID_NDK_HOME=$ANDROID_SDK_ROOT/ndk/26.1.10909125
cd port/android
sh tools/fetch-sdl2.sh
sh tools/fetch-rw36.sh
sh tools/fetch-eax.sh
sh tools/fetch-openal.sh
gradle assembleDebug
# app/build/outputs/apk/debug/app-debug.apk
```

Needs JDK 17, Android SDK 34, build-tools 34.0.0, NDK 26.1.10909125, CMake 3.22.1
and the NDK's CMake or a newer one (OpenAL Soft builds with it).

## Install

```sh
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

Logs (including the game's stdout/stderr) are under the `gtasa-android` tag:

```sh
adb logcat -s gtasa-android
```

## Roadmap

| Build | What lands |
|---|---|
| 1 | APK pipeline, window, GL ES 2 context, touch |
| 2 | SDL2 Android backend |
| 3 | The game: src/, platform layer, GL ES 2 renderer, game-folder gate |
| 4 | Touch controls (on-screen pad), menus, physical controller |
| 5 | Camera fix, pad that adapts to foot/vehicle/menu |
| 6 | Input hardening, modloader (loose files and models) |
| 7 | Always-on joypad (console mode), right-stick camera, OpenAL sound |
| 8 | Real Vorbis decoder, audio waits with a timeout, `port.log` |
| 9 | PlayStation-style overlay, vehicle camera fix (trigger release) |
