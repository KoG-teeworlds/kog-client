#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd -P)"
script="$root/cmake/KogTrustAnchors.cmake"
work=$(mktemp -d "${TMPDIR:-/tmp}/kog-anchors.XXXXXX")
trap 'rm -rf "$work"' EXIT
key=$(printf 'ab%.0s' $(seq 32))

check() {
  local want=$1 channel=$2 pins=$3 what=$4 status=0
  cmake -DKOG_CHANNEL="$channel" -DKOG_TRUST_PINS="$pins" -P "$script" >"$work/out" 2>&1 || status=$?
  if [ "$want" = ok ] && [ "$status" -ne 0 ]; then cat "$work/out" >&2; echo "FAIL: $what was refused" >&2; exit 1; fi
  if [ "$want" = refused ] && [ "$status" -eq 0 ]; then echo "FAIL: $what was accepted" >&2; exit 1; fi
  echo "ok    $what"
}

pins() {
  printf '// BEGIN stable\nstatic const char *const KOG_TRUST_ANCHORS_STABLE[] = {%s};\n// END stable\n' "$1" > "$work/pins.h"
  echo "$work/pins.h"
}

check ok canary "$root/src/engine/client/kog_trust_pins.h" "the canary anchors in the header"
check ok dev "$root/src/engine/client/kog_trust_pins.h" "the dev anchors in the header"
check refused stable "$(pins '"", ""')" "two empty stable anchors"
check refused stable "$(pins '')" "an empty stable array"
check refused stable "$(pins '""'$'\n''// "'"$key"'"')" "a key that is only in a comment"
check refused stable "$(pins '"abc", ""')" "a key that is too short"
check refused stable "$(pins '"'"${key%??}"'AB", ""')" "a key in upper case"
check refused stable "$(pins '"'"$key"'", "zz"')" "a bad second entry next to a good one"
check ok stable "$(pins '"'"$key"'", ""')" "one key and an empty rotation slot"
check ok stable "$(pins '"'"$key"'", "'"$key"'"')" "two keys"
check refused stable "$work/missing.h" "a missing header"
check refused canary "$(pins '"'"$key"'"')" "a header without the channel's array"
echo "trust_anchors: ok"
