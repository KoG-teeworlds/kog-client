#!/bin/sh
# usage: build-kog-client.sh SOURCE OUTPUT -- the KoG client with the journey commands (-DKOG_JOURNEY=ON, never shipped)
set -eu
src=$1 out=$2
cmake -S "$src" -B /tmp/kog-build -G Ninja -DCMAKE_BUILD_TYPE=Release -DPREFER_BUNDLED_LIBS=OFF -DCLIENT=ON -DSERVER=OFF -DTOOLS=OFF \
    -DVULKAN=OFF -DVIDEORECORDER=OFF -DAUTOUPDATE=OFF -DKOG_JOURNEY=ON -DCMAKE_SKIP_BUILD_RPATH=ON "-DCMAKE_RUNTIME_OUTPUT_DIRECTORY=$out"
cmake --build /tmp/kog-build --target game-client
rm -rf /tmp/kog-build
