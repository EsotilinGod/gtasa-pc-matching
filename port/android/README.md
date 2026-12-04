# Android port

Native Android port of the PC decompilation. **Build 1** is the toolchain and
packaging proof: a real APK that installs, opens a fullscreen GL ES 2 surface
and reacts to touch. The game itself is wired in from build 2 onwards.

The APK contains **no game assets**. You need your own copy of PC GTA San
Andreas 1.0 on the phone; the app will ask for that folder on first run once
the platform layer lands.

## Build 1

- `app/src/main/cpp/main.c` — `android_main` on `native_app_glue`, EGL + GL ES 2,
  lifecycle handling (`APP_CMD_INIT_WINDOW` / `TERM_WINDOW` / focus), touch input.
- `app/src/main/cpp/CMakeLists.txt` — arm64-v8a shared library `libmain.so`.
- `app/src/main/AndroidManifest.xml` — `android.app.NativeActivity`, no Java.
- `.github/workflows/android.yml` — builds `app-debug.apk` on every push that
  touches `port/android/`, uploads it as an artifact.

## Build locally

```sh
export ANDROID_SDK_ROOT=/path/to/android-sdk
export ANDROID_NDK_HOME=$ANDROID_SDK_ROOT/ndk/26.1.10909125
cd port/android
gradle assembleDebug
# app/build/outputs/apk/debug/app-debug.apk
```

Needs JDK 17, Android SDK 34, build-tools 34.0.0, NDK 26.1.10909125, CMake 3.22.1.

## Install

```sh
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

The debug APK is signed with the standard debug key, so it installs directly.
Tapping the screen changes the clear colour and logs the touch to logcat under
the `gtasa-android` tag.

## Roadmap

| Build | What lands |
|---|---|
| 1 | APK pipeline, window, GL ES 2 context, touch |
| 2 | SDL2 Android backend + the port's platform layer (`osw_android.cpp`) |
| 3 | Game files importer (SAF), asset mounting, case-insensitive paths |
| 4 | Touch controls, menus, physical controller |
| 5 | OpenAL Soft audio, movies |
| 6 | Performance pass, release signing |
