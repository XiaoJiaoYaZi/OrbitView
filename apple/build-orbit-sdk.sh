#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
sdk=${1:-macos}
case "$sdk" in
  macos|iphoneos|iphonesimulator) ;;
  *) echo 'Expected macos, iphoneos or iphonesimulator' >&2; exit 2 ;;
esac
native=${MAPNATIVE_SOURCE_DIR:-../MapNative}
export PATH="$QT_MAC/bin:$PATH"
out=$PWD/build-sdk-$sdk
args=(-DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_BUILD_TYPE=Release -DQT_HOST_PATH="$QT_MAC" -DCMAKE_INSTALL_PREFIX="$PWD/thirdparty/mapnative/$sdk")
if [[ $sdk == macos ]]; then
 cmake -S "$native/platform/qt/apple-orbit" -B "$out" -G Ninja "${args[@]}" -DCMAKE_PREFIX_PATH="$QT_MAC" -DCMAKE_OSX_DEPLOYMENT_TARGET=14.0
else
 if [[ $sdk == iphonesimulator ]]; then kit=$QT_SIM; else kit=$QT_IOS; fi
 "$kit/bin/qt-cmake" -S "$native/platform/qt/apple-orbit" -B "$out" -G Ninja "${args[@]}" -DCMAKE_OSX_SYSROOT="$sdk" -DCMAKE_OSX_DEPLOYMENT_TARGET=16.0
fi
cmake --build "$out" -j4
cmake --install "$out"
