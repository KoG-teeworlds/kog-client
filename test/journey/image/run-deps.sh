#!/bin/sh
# What the journey needs at run time: a virtual display, software OpenGL, ffmpeg for the video and Pillow for the diff.
set -eu
apt-get update
apt-get install -y --no-install-recommends \
    xvfb xauth xdotool ffmpeg python3 python3-pil libgl1-mesa-dri libglx-mesa0 libegl1 \
    libcurl4t64 libfreetype6 libglew2.2 libnotify4 libogg0 libopus0 libopusfile0 libpng16-16t64 libsdl2-2.0-0 libsqlite3-0 libssl3t64 libwavpack1 \
    ca-certificates
rm -rf /var/lib/apt/lists/*
