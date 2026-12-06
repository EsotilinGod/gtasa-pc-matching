# GTA SA Port 1.0.1 — the game files can live anywhere

**1.0.1 is a small launcher update.** The game itself is unchanged from 1.0.
The point of this release is simple: people were stuck on "create a folder
called GTA-SA". They do not have to any more.

The APK still contains **no game assets**. You supply your own PC GTA San
Andreas 1.0 folder, wherever you keep it.

---

## What changed

### Choose folder

The launcher's **GAME FILES** section now has a **Choose folder** button next
to the path field. It opens an in-app folder browser:

- **Up** to go to the parent folder;
- **New folder** to create one (for example `GTA-SA`) without leaving the app;
- a list of subfolders, with `✓ game files` next to any folder that already has
  `models/gta3.img` and `data/gta.dat`;
- a status line for the current folder, so you can see whether you are in the
  right place before you commit;
- **Use this folder** to point the port at it.

The typed path field is still there for anyone who prefers it.

### Find automatically

On start, if the saved folder does not have the game files, the launcher looks
in the usual places:

- `/storage/emulated/0/GTA-SA`, `GTA SA`, `GTA San Andreas`, `GTASA`,
  `San Andreas`, ...
- `Download/`, `Documents/`, `Games/`, `GTA/` and the same names inside them;
- one level inside the storage root and `Download/`.

If it finds a folder with `models/gta3.img` and `data/gta.dat`, it fills in the
path and says so. There is also a **Find automatically** button, so you can run
the search after copying files without restarting the app.

### A clearer "game files needed" dialog

The dialog shown when PLAY cannot find the files now says the files can be
anywhere, explains the required layout, and has a **Choose folder** button
next to **Recheck**.

### Everything else is 1.0

- PlayStation-style touch pad (symbols, colours, shoulders, Start/Select,
  L3/R3) and the vehicle-camera trigger fix.
- OpenAL/OpenSL ES sound with real Ogg Vorbis decoding, and the launcher's
  **Sound** switch for devices whose output misbehaves.
- Modloader loose files and `models/modloader.img`.
- Launcher icon, `port.log`, **Copy log**, resolution/fullscreen/sensitivity
  settings.

Version `1.0.1` (versionCode 13), same signing key as 1.0, so it installs over
it and keeps saves and settings.

---

## Install

1. Install `GTA-SA-Port-1.0.1.apk` on an **arm64-v8a** phone running
   **Android 7.0 (API 24) or newer**.
2. Copy your PC GTA San Andreas 1.0 folder anywhere you like.
3. Open the app, grant **All files access**, tap **Choose folder** (or **Find
   automatically**) if the path is not already right, then **PLAY**.

The launcher shows `Build 1.0.1 (13)`. In game, the pad shows `PS PAD 1.0.1`
in the bottom-left corner.

---

## The honest part, again

This is still a vibecoded hobby port, not a commercial release. Back up your
saves. `.asi` and CLEO plugins do not run (they are 32-bit x86 Windows code);
whole-`gta3.img` mods are skipped; the renderer is OpenGL ES 2; there is no
online multiplayer.

If the game does not start, open the launcher and tap **Copy log**, then send
the log with your phone model and Android version.
