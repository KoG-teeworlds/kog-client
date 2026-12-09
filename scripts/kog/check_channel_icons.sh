#!/usr/bin/env bash
# The channel icons (canary, dev) must exist, match the channel list of the code, and not be stale against their inputs.
set -u
cd "$(dirname "$0")/../.." || exit 1
fail=0
bad() { echo "channel icons: $1" >&2; fail=1; }

id=$(sed -n 's/^#define KOG_CLIENT_EXECUTABLE "\(.*\)"/\1/p' src/game/kog_version.h)
code=$(sed -n 's/^[[:space:]]*{EKogChannel::[A-Z]*, "\([a-z]*\)", "\(.*\)"},/\1 \2/p' src/game/kog_channel.h)
cmake=$(sed -n 's/.*KOG_CHANNEL MATCHES "^(\(.*\))\$".*/\1/p' CMakeLists.txt | tr '|' '\n' | sort | tr '\n' ' ')
script=$(sed -n 's/^    "\([a-z]*\)",$/\1/p' scripts/kog/make_channel_icons.py | sort | tr '\n' ' ')
names=$(echo "$code" | cut -d' ' -f1 | sort | tr '\n' ' ')

[ -n "$code" ] || bad "no channels found in src/game/kog_channel.h"
[ "$names" = "$cmake" ] || bad "channels differ: kog_channel.h has [$names], CMakeLists.txt has [$cmake]"
[ "$names" = "$(echo "$script stable" | tr -s ' ' '\n' | sort | tr '\n' ' ')" ] || bad "channels differ: kog_channel.h has [$names], make_channel_icons.py has [$script] plus stable"

while read -r name icon; do
  [ -f "data/$icon" ] || bad "data/$icon of channel $name is missing"
  [ "$name" = stable ] && [ "$icon" != kog_icon.png ] && bad "stable must keep data/kog_icon.png"
  [ "$name" = stable ] && continue
  for f in "$id.ico" "$id.icns" "$id.rc" "${id}_16x16x32.png" "${id}_512x512x32.png"; do
    [ -f "other/icons/$name/$f" ] || bad "other/icons/$name/$f is missing"
  done
  cmp -s "data/$icon" data/kog_icon.png && bad "$name has the same window icon as stable"
done <<< "$code"
[ "$(echo "$code" | cut -d' ' -f2 | sort -u | wc -l)" = "$(echo "$code" | wc -l)" ] || bad "two channels share a window icon"

hashes=""
for f in $(echo "$script" | tr ' ' '\n' | sed '/^$/d'); do
  [ -f "other/brand/logo/env/$f/logo_short_black.1024.png" ] || bad "other/brand/logo/env/$f/logo_short_black.1024.png is missing (scripts/kog/sync_brand.sh)"
  hashes="$hashes$(shasum -a 256 "other/brand/logo/env/$f/logo_short_black.1024.png" | cut -d' ' -f1)"
done
want=$(printf '%s%s' "$hashes" "$(shasum -a 256 scripts/kog/make_channel_icons.py | cut -d' ' -f1)" | shasum -a 256 | cut -d' ' -f1)
[ "$(cut -d' ' -f1 other/icons/channel_inputs.sha256)" = "$want" ] || bad "stale: run scripts/kog/make_channel_icons.py and commit the result"
exit $fail
