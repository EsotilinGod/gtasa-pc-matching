# Launcher icon

`ic_launcher.png` is the square source art for the app icon. It was supplied by
the project owner, not downloaded from a third party. The project owner is
responsible for having the right to use it; replace this file if you do not.

The Android resources are generated from it:

```sh
cd port/android
python3 tools/make-icon.py
```

That writes:

- `app/src/main/res/mipmap-{mdpi,hdpi,xhdpi,xxhdpi,xxxhdpi}/ic_launcher.png`
  (legacy icon, rounded corners);
- `.../ic_launcher_round.png` (circular, for launchers that ask for it);
- `.../ic_launcher_foreground.png` (the adaptive-icon front layer).

The adaptive icon itself is `app/src/main/res/mipmap-anydpi-v26/ic_launcher.xml`
(and `ic_launcher_round.xml`), with the background colour in
`app/src/main/res/values/colors.xml`. The manifest points at
`@mipmap/ic_launcher` and `@mipmap/ic_launcher_round`.

To use a different image, replace `icon/ic_launcher.png` with a square PNG and
run the script again.
