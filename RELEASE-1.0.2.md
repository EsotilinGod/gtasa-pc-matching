# GTA SA Port 1.0.2 — the modloader port, stage 1

**This is the first stage of porting PC Mod Loader's features to the Android
port.** The `.asi` itself cannot be ported — it is a 32-bit Windows DLL — so
the port reimplements its behaviour in the platform layer. 1.0.2 adds the
pieces that make most PC mods work:

1. **data-file merging** (PC modloader's `std.data`);
2. **mod `.img` archives** (PC modloader's `std.img`);
3. **`modloader.ini`** load priority and the mod disable list.

The APK still contains **no game assets**. You supply your own PC GTA San
Andreas 1.0 folder.

---

## What changed

### Data-file merging

PC mods often ship only the lines they change: one car in `handling.cfg`, one
`IMG` line in `gta.dat`, one surface in `surface.dat`. Replacing the whole
file would lose the game's other lines. The port now merges the mod's lines
into the game's file, the way PC modloader does:

- `gta.dat` and `default.dat` — lines are appended if they are not already
  there;
- `handling.cfg`, `pedstats.dat`, `surface.dat`, `surfinfo.dat`,
  `surfaud.dat` — a mod line replaces the game line with the same first token
  (the vehicle or surface name); new lines are appended.

Files with multi-line or sectioned entries — `weapon.dat`, `melee.dat`,
`carmods.dat`, `object.dat`, `fistfite.dat` — are still replaced whole: a
line-by-line merge would mangle their entries, and mods that change them ship
the complete file.

The merged copies are written to `models/modloader_data/` and the game is
handed those. A mod that puts `handling.cfg` at its own root (instead of
`data/handling.cfg`) is merged too.

Structured files (`ide`, `ipl`, `timecyc.dat`, `water.dat`, `plants.dat`,
`popcycle.dat`, `fonts.dat`) are still replaced whole: their syntax is not
line-independent, and mods ship them complete.

### Mod `.img` archives

An `.img` a mod ships is opened instead of the game's, including a whole
replacement `gta3.img`. The CD stream asks the modloader first, so a
`gta.dat` line like `IMG MODELS\NEW.IMG` finds the mod's archive.

Only use a replacement `gta3.img` whose contents you trust: a partial or
broken archive breaks streaming.

### modloader.ini — priority and turning a mod off

PC modloader writes `modloader.ini` in the `modloader` folder. The port reads
the two sections that decide what loads:

```ini
[Profiles.Default.Priority]
My car mod = 50

[Profiles.Default.IgnoreMods]
Broken map = 1
```

A higher priority loads later, so it wins when two mods replace the same file
or line. `IgnoreMods` skips a mod without deleting it. A mod is named by its
folder, or by its file name (without the extension) for a file at the
`modloader` root. The older top-level `[Priority]` and `[IgnoreMods]` sections
are accepted too, and the log says how many mods were disabled.

### Logging

`port.log` now says how many data files were merged, and a failed merge says
which file and why. The existing **Copy log** button in the launcher copies
it.

### Everything from 1.0.1

- Folder picker: the game files can live in any folder; **Choose folder** and
  **Find automatically**.
- PlayStation-style touch pad, vehicle-camera fix, OpenAL/OpenSL ES sound with
  real Ogg Vorbis decoding, app icon, resolution/fullscreen/sensitivity
  settings.

Version `1.0.2` (versionCode 14), same signing key, so it installs over 1.0.1
and keeps saves and settings.

---

## Install

1. Install `GTA-SA-Port-1.0.2.apk` on an **arm64-v8a** phone running
   **Android 7.0 (API 24) or newer**.
2. Copy your PC GTA San Andreas 1.0 folder anywhere you like.
3. Open the app, grant **All files access**, pick the folder if needed, then
   **PLAY**.

The launcher shows `Build 1.0.2 (14)`. In game, the pad shows `PS PAD 1.0.2`
in the bottom-left corner.

---

## Mods

```
GTA-SA/modloader/My car mod/infernus.dff
GTA-SA/modloader/My car mod/infernus.txd
GTA-SA/modloader/Handling/data/handling.cfg
GTA-SA/modloader/Map/data/gta.dat
GTA-SA/modloader/Map/models/new.img
```

- Loose models and textures (and binary `.ipl` maps) are packed into
  `models/modloader.img`, read before `gta3.img`.
- Flat data files are merged line by line.
- Other files the game opens by name are opened from the mod.
- Mod `.img` files are opened instead of the game's.
- A higher `modloader.ini` priority loads later, so it wins; otherwise the
  later folder name wins.
- Extract `.zip`/`.rar`/`.7z` first, and restart after changing mods.

---

## Still not ported

- **CLEO `.cs` scripts** — a later stage (the game's SCM VM makes this the
  realistic route for script mods).
- **ASI plugins** — 32-bit x86 Windows DLLs; cannot run on arm64. Specific
  features can be rebuilt natively.
- **FXT** text overrides, named profiles (only `Profiles.Default` is read),
  hot-reload.
- **Structured mergers** for `ide`/`ipl`/`timecyc`/`water`/`plants`/`popcycle`.

---

## The honest part

This is still a vibecoded hobby port, not a commercial release. Back up your
saves. `.asi` and CLEO plugins do not run; whole-`gta3.img` mods are used
as-is and can break streaming if the archive is bad; the renderer is OpenGL ES
2; there is no online multiplayer.

If a mod does not load, open the launcher, tap **Copy log**, and send the log
with the mod's folder name and your phone model.
