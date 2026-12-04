#!/bin/sh
# Fetch SDL2 for the Android build and copy its Java activity classes into the
# app. Run once locally; CI runs it on every build (cached).
set -eu

cd "$(dirname "$0")/.."

VERSION="${SDL2_VERSION:-2.30.9}"
DEST="third_party/SDL2"

if [ ! -f "$DEST/CMakeLists.txt" ]; then
    echo "fetching SDL2 $VERSION ..."
    mkdir -p third_party
    TMP="$(mktemp -d)"
    curl -fL --retry 3 -o "$TMP/sdl2.tar.gz" \
        "https://github.com/libsdl-org/SDL/releases/download/release-$VERSION/SDL2-$VERSION.tar.gz"
    tar -xzf "$TMP/sdl2.tar.gz" -C third_party
    mv "third_party/SDL2-$VERSION" "$DEST"
    rm -rf "$TMP"
fi

mkdir -p app/src/main/java
cp -r "$DEST/android-project/app/src/main/java/org" app/src/main/java/

echo "SDL2 ready at $DEST"
