#!/bin/sh
# Fetch the SDL2 sources used by the Android build.
#
# The Java activity classes SDL2 needs are vendored in app/src/main/java/org/
# (zlib licence), so this only fetches the C sources and removes SDL2's own
# Gradle template: its bundled gradle-wrapper.jar trips CI wrapper validation.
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

rm -rf "$DEST/android-project"

echo "SDL2 ready at $DEST"
