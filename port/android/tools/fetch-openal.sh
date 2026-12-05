#!/bin/sh
# Fetch and build OpenAL Soft for Android (arm64-v8a), statically.
#
# The port's audio device (port/linux/audio/dsound_openal.cpp) is DirectSound on
# OpenAL Soft: a secondary buffer is an OpenAL source playing a callback buffer
# (AL_SOFT_callback_buffer, OpenAL Soft 1.21 or later), and EAX's reverb is
# OpenAL's EFX. Android has no OpenAL, so this builds it for the NDK's OpenSL ES
# backend and leaves a static libopenal.a and its headers in
# third_party/openal for the app's CMake to link into libmain.so.
#
# Re-run after changing the version; an existing build is left alone.
set -eu

cd "$(dirname "$0")/.."

VERSION="${OPENAL_VERSION:-1.23.1}"
SHA256="${OPENAL_SHA256:-796f4b89134c4e57270b7f0d755f0fa3435b90da437b745160a49bd41c845b21}"
DEST="third_party/openal"
BUILD="third_party/openal-build"

if [ -f "$DEST/lib/libopenal.a" ] && [ -f "$DEST/include/AL/al.h" ]; then
    echo "OpenAL Soft ready at $DEST"
    exit 0
fi

# The NDK the app is built with, for its toolchain file.
NDK=""
if [ -n "${ANDROID_HOME:-}" ] && [ -d "$ANDROID_HOME/ndk/26.1.10909125" ]; then
    NDK="$ANDROID_HOME/ndk/26.1.10909125"
fi
if [ -z "$NDK" ]; then
    NDK="${ANDROID_NDK_HOME:-${ANDROID_NDK_ROOT:-}}"
fi
if [ -z "$NDK" ] && [ -n "${ANDROID_HOME:-}" ] && [ -d "$ANDROID_HOME/ndk" ]; then
    NDK="$(ls -d "$ANDROID_HOME"/ndk/* | sort -V | tail -1)"
fi
if [ -z "$NDK" ] || [ ! -f "$NDK/build/cmake/android.toolchain.cmake" ]; then
    echo "fetch-openal.sh: no NDK found (set ANDROID_NDK_HOME)" >&2
    exit 1
fi

echo "fetching OpenAL Soft $VERSION ..."
mkdir -p third_party
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
curl -fL --retry 3 -o "$TMP/openal.tar.bz2" \
    "https://openal-soft.org/openal-releases/openal-soft-$VERSION.tar.bz2"
echo "$SHA256  $TMP/openal.tar.bz2" | sha256sum -c -
if ! tar -xjf "$TMP/openal.tar.bz2" -C "$TMP" 2>/dev/null; then
    # no bzip2 on the machine: Python's bz2 is in the standard library
    python3 - "$TMP/openal.tar.bz2" "$TMP" <<'PY'
import bz2, io, sys, tarfile
data = bz2.decompress(open(sys.argv[1], 'rb').read())
tarfile.open(fileobj=io.BytesIO(data)).extractall(sys.argv[2])
PY
fi

echo "building OpenAL Soft $VERSION for arm64-v8a (OpenSL ES) ..."
rm -rf "$BUILD"
cmake -S "$TMP/openal-soft-$VERSION" -B "$BUILD" \
    -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI=arm64-v8a \
    -DANDROID_PLATFORM=android-24 \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
    -DLIBTYPE=STATIC \
    -DALSOFT_UTILS=OFF \
    -DALSOFT_EXAMPLES=OFF \
    -DALSOFT_INSTALL=OFF \
    -DALSOFT_EMBED_HRTF_DATA=OFF \
    -DALSOFT_BACKEND_OPENSL=ON \
    -DALSOFT_BACKEND_WAVE=OFF \
    -DALSOFT_BACKEND_PIPEWIRE=OFF \
    -DALSOFT_BACKEND_PULSEAUDIO=OFF \
    -DALSOFT_BACKEND_ALSA=OFF \
    -DALSOFT_BACKEND_OSS=OFF \
    -DALSOFT_BACKEND_SNDIO=OFF \
    -DALSOFT_BACKEND_JACK=OFF \
    -DALSOFT_BACKEND_PORTAUDIO=OFF \
    -DALSOFT_BACKEND_OBOE=OFF \
    -DALSOFT_BACKEND_SDL2=OFF
cmake --build "$BUILD" -j 2

mkdir -p "$DEST/lib" "$DEST/include"
cp "$BUILD/libopenal.a" "$DEST/lib/"
cp -R "$TMP/openal-soft-$VERSION/include/AL" "$DEST/include/"
rm -rf "$BUILD"

echo "OpenAL Soft ready at $DEST"
