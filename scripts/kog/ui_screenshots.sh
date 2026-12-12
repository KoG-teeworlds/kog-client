#!/usr/bin/env bash
# usage: ui_screenshots.sh DIRECTORY EXECUTABLE OUTPUT
# Runs the client built with -DKOG_UI_CAPTURE=ON under Xvfb with software OpenGL once per theme and window size. Each run takes a
# picture of every scene of src/game/client/components/kog/kog_ui_capture.cpp and quits. The pictures and contact sheets go to OUTPUT.
# Fails on a crash, a missing or empty picture, or a failed check of the report (streamer mode hides the secrets). See docs/UI-DESIGN.md section 8.
set -uo pipefail

dir=$(cd "${1:?directory}" && pwd)
exe=${2:?executable}
out=$(mkdir -p "${3:?output}" && cd "$3" && pwd)
src=$(cd "$(dirname "$0")/../.." && pwd)
# One run per look: name and the settings that make it. v1 is the look before the v2 switch (cl_kog_ui_v2 0), the others are the v2 look
# in each theme of themes.json of the protocol repository and the seasons pinned; add a line when the client has a new theme.
variants=${KOG_UI_VARIANTS:-"v1-glass:cl_kog_ui_v2 0,cl_kog_theme 3
v1-dark:cl_kog_ui_v2 0,cl_kog_theme 1
v1-light:cl_kog_ui_v2 0,cl_kog_theme 2
v1-classic:cl_kog_ui_v2 0,cl_kog_theme 0
v2-glass:cl_kog_ui_v2 1,cl_kog_theme 3,cl_kog_theme_season off
v2-base:cl_kog_ui_v2 1,cl_kog_theme 1,cl_kog_theme_season off
v2-light:cl_kog_ui_v2 1,cl_kog_theme 2,cl_kog_theme_season off
v2-high-contrast:cl_kog_ui_v2 1,cl_kog_theme 4,cl_kog_theme_season off
v2-christmas:cl_kog_ui_v2 1,cl_kog_theme 1,cl_kog_theme_season pin:christmas
v2-halloween:cl_kog_ui_v2 1,cl_kog_theme 1,cl_kog_theme_season pin:halloween
v2-birthday:cl_kog_ui_v2 1,cl_kog_theme 1,cl_kog_theme_season pin:birthday
v2-newyear:cl_kog_ui_v2 1,cl_kog_theme 1,cl_kog_theme_season pin:newyear
v2-glass-christmas:cl_kog_ui_v2 1,cl_kog_theme 3,cl_kog_theme_season pin:christmas"}
sizes=${KOG_UI_SIZES:-"1280x720 800x600"}
extra=${KOG_UI_EXTRA:-}

scenes=$(grep -o '{"[a-z-]*", EScreen' "$src/src/game/client/components/kog/kog_ui_capture.cpp" | sed 's/{"\([a-z-]*\)".*/\1/')
[ -n "$scenes" ] || { echo "ui screenshots: no scenes found in the capture component" >&2; exit 1; }
status=0
work=$(mktemp -d)

while IFS=: read -r name settings; do
  [ -n "$name" ] || continue
  args=()
  IFS=, read -r -a parts <<< "$settings"
  for part in "${parts[@]}"; do args+=("$part"); done
  for size in $sizes; do
    prefix="$name-$size"
    run="$work/$prefix"
    mkdir -p "$run/home" "$run/data"
    echo "--- $prefix"
    (
      cd "$dir" || exit 1
      export HOME="$run/home" XDG_DATA_HOME="$run/data" SDL_AUDIODRIVER=dummy LIBGL_ALWAYS_SOFTWARE=1 KOG_UI_CAPTURE_PREFIX="$prefix"
      # shellcheck disable=SC2086
      timeout 240 xvfb-run -a -s "-screen 0 ${size}x24" "./$exe" \
        "gfx_fullscreen 0" "gfx_screen_width ${size%x*}" "gfx_screen_height ${size#*x}" "gfx_borderless 0" \
        "${args[@]}" "cl_save_settings 0" "snd_enable 0" "cl_menu_map \"\"" "stdout_output_level 1" "logfile $run/client.log" $extra \
        < /dev/null > "$run/stdout.txt" 2>&1
    )
    rc=$?
    if [ "$rc" -ne 0 ]; then echo "ui screenshots: $prefix exit code $rc" >&2; status=1; fi
    if grep -a -i -E 'assert|segmentation|terminate called|aborted \(core dumped\)|addresssanitizer|unhandled exception' "$run/client.log" "$run/stdout.txt" > "$run/crash.txt" 2>/dev/null; then
      echo "ui screenshots: crash markers in $prefix:" >&2; head -n 5 "$run/crash.txt" >&2; status=1
    fi
    shots=$(find "$run/data" -type d -name ui-capture | head -n 1)
    if [ -z "$shots" ]; then echo "ui screenshots: $prefix wrote no pictures" >&2; status=1; continue; fi
    mkdir -p "$out/$prefix"
    cp "$shots"/* "$out/$prefix/" 2>/dev/null
    cp "$run/client.log" "$out/$prefix/client.log" 2>/dev/null
    for scene in $scenes; do
      png="$out/$prefix/$prefix-$scene.png"
      if [ ! -s "$png" ]; then echo "ui screenshots: missing $prefix/$scene" >&2; status=1; continue; fi
      colors=$(identify -format '%k' "$png" 2>/dev/null || echo 0)
      if [ "${colors:-0}" -lt 16 ]; then echo "ui screenshots: $prefix/$scene is empty or one colour ($colors colours)" >&2; status=1; fi
    done
    report="$out/$prefix/$prefix-report.txt"
    if [ ! -s "$report" ]; then echo "ui screenshots: $prefix has no report" >&2; status=1
    elif grep -q FAILED "$report"; then echo "ui screenshots: failed checks in $prefix:" >&2; grep FAILED "$report" >&2; status=1; fi
    (cd "$out/$prefix" && montage -label '%t' -tile 4x -geometry 480x270+6+6 -background '#1c1c22' -fill white -pointsize 14 $(for s in $scenes; do echo "$prefix-$s.png"; done) "../sheet-$prefix.png" 2>/dev/null) \
      || echo "ui screenshots: no contact sheet for $prefix" >&2
  done
done <<< "$variants"

# one picture of every theme: the first size of each, all scenes
first=${sizes%% *}
files=""
while IFS=: read -r name _; do [ -n "$name" ] || continue; for scene in $scenes; do
  f="$out/$name-$first/$name-$first-$scene.png"; [ -s "$f" ] && files="$files $f"
done; done <<< "$variants"
# shellcheck disable=SC2086
[ -n "$files" ] && montage -label '%t' -tile 6x -geometry 320x180+4+4 -background '#1c1c22' -fill white -pointsize 11 $files "$out/contact-sheet.png" 2>/dev/null

rm -rf "$work"
[ "$status" -eq 0 ] && echo "ui screenshots: ok" || echo "ui screenshots: FAILED" >&2
exit $status
