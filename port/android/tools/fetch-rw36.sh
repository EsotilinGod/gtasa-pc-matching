#!/bin/sh
# Fetch RenderWare 3.6's public headers (rwcore.h, rpworld.h ...), the same ones
# the matching build and the Linux port compile against. Only headers: no game
# files. They come out of the project's buildtools zip, checked against
# tools/deps-zip.sha256, exactly as .github/workflows/linux-port.yml does it.
set -eu

cd "$(dirname "$0")/.."
ROOT=$(cd ../.. && pwd)

DEST="third_party/rw36"

if [ ! -f "$DEST/Graphics/rwsdk/include/d3d9/rwcore.h" ]; then
    echo "fetching RenderWare 3.6 headers ..."
    mkdir -p third_party
    TMP="$(mktemp -d)"
    trap 'rm -rf "$TMP"' EXIT
    ZIP="$TMP/gtasa-buildtools.zip"
    curl -fsSL --retry 5 --retry-all-errors --retry-max-time 300 -o "$ZIP" \
        "https://gtasa.alma.mu/gtasa-buildtools.zip?v=$(cut -c1-64 "$ROOT/tools/deps-zip.sha256")"
    if ! echo "$(cat "$ROOT/tools/deps-zip.sha256")  $ZIP" | sha256sum --check --status; then
        echo "gtasa-buildtools.zip doesn't match tools/deps-zip.sha256" >&2
        exit 1
    fi
    unzip -q "$ZIP" 'deps/rw36/RW36/Graphics/rwsdk/*' -d "$TMP"
    mkdir -p "$DEST/Graphics/rwsdk/include"
    cp -r "$TMP/deps/rw36/RW36/Graphics/rwsdk/include/d3d9" "$DEST/Graphics/rwsdk/include/"
fi

echo "RenderWare headers ready at $DEST"
