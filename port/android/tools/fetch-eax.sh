#!/bin/sh
# Fetch Creative's EAX 4.0 eax.h, which the game's audio units include by their
# relative path (src/Game/Audio/AEAudioChannel.cpp: ../../../deps/eax40/include/eax.h).
#
# The Linux port gets it from the buildtools zip (tools/fetch-deps.py); the Android
# build needs only this one header, so it comes straight from Jedi Academy's
# released source (the same file and sha256) into deps/eax40/include.
set -eu

cd "$(dirname "$0")/../../.."

DEST="deps/eax40/include"
SHA256="10b2b2c4532185009280e64200c892e470dfe59fba2be3d74a6074709eb55b97"

if [ -f "$DEST/eax.h" ] && echo "$SHA256  $DEST/eax.h" | sha256sum -c --status; then
    echo "eax.h ready at $DEST"
    exit 0
fi

echo "fetching eax.h ..."
mkdir -p "$DEST"
TMP="$(mktemp)"
trap 'rm -f "$TMP"' EXIT
curl -fsSL --retry 3 -o "$TMP" \
    "https://raw.githubusercontent.com/grayj/Jedi-Academy/master/codemp/client/eax/eax.h"
echo "$SHA256  $TMP" | sha256sum -c -
mv "$TMP" "$DEST/eax.h"
echo "eax.h ready at $DEST"
