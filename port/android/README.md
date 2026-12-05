# Android port

Native Android port of the PC decompilation. The APK contains **no game
assets**: you need your own copy of PC GTA San Andreas 1.0 on the phone.

### Signing

`keystore/debug.keystore` is a fixed sideloading key (alias `gtasa`,
password `gtasaport`). CI signs every APK with it, so a new build installs
over the previous one; Android will not install an update signed with a
different key. It is not a store key.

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
gradle assembleDebug
# app/build/outputs/apk/debug/app-debug.apk
```

Needs JDK 17, Android SDK 34, build-tools 34.0.0, NDK 26.1.10909125, CMake 3.22.1.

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
| 5 | Audio (OpenAL Soft), movies (FFmpeg), user tracks |
| 6 | Performance pass, release signing |
