#!/bin/sh
# usage: build-ddnet.sh OUTPUT -- the vanilla DDNet client and server from the pinned source release (checksum below)
set -eu
out=$1
version=20.2.1
sha256=e0bd3b9c4216764f6516db4800a639f477af44a7351808132101afa7bb11da50
cd /tmp
curl --proto '=https' --tlsv1.2 -fsSL -o ddnet.tar.xz "https://ddnet.org/downloads/DDNet-$version.tar.xz"
echo "$sha256  ddnet.tar.xz" | sha256sum -c -
tar -xJf ddnet.tar.xz
cmake -S "DDNet-$version" -B ddnet-build -G Ninja -DCMAKE_BUILD_TYPE=Release -DPREFER_BUNDLED_LIBS=OFF -DCLIENT=ON -DSERVER=ON -DTOOLS=OFF \
    -DVULKAN=OFF -DVIDEORECORDER=OFF -DAUTOUPDATE=OFF -DCMAKE_SKIP_BUILD_RPATH=ON "-DCMAKE_RUNTIME_OUTPUT_DIRECTORY=$out"
cmake --build ddnet-build --target game-client game-server
mkdir -p "$out"
mkdir -p "$out/data"
cp -r "DDNet-$version/data/." "$out/data/"
cp "DDNet-$version/storage.cfg" "$out/storage.cfg"
rm -rf ddnet.tar.xz "DDNet-$version" ddnet-build
