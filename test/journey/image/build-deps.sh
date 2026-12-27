#!/bin/sh
# The compilers and libraries to build the KoG client and the DDNet client and server (the Debian packages of the image).
set -eu
apt-get update
apt-get install -y --no-install-recommends \
    build-essential ca-certificates cargo cmake curl git ninja-build pkg-config python3 rustc xz-utils \
    libcurl4-openssl-dev libfreetype6-dev libglew-dev libogg-dev libopus-dev libopusfile-dev libpng-dev \
    libnotify-dev libsdl2-dev libsqlite3-dev libssl-dev libwavpack-dev
rm -rf /var/lib/apt/lists/*
