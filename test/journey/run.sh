#!/usr/bin/env bash
# usage: test/journey/run.sh [selftest] [--client kog|ddnet|both] [--kog-server-image REF] [--client-setting SETTING] [--update-baselines] [--out DIR]
# Builds the image (docs/JOURNEY-TEST.md) and plays the journey in a container without network. The result is in DIR
# (default test/journey/out): video.mp4, shots, diffs, logs, report.json, timeline.txt and summary.md, one folder per client.
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
client=both
image_ref=""
update=""
out="$here/out"
selftest=""
extra=()

while [ $# -gt 0 ]; do
  case $1 in
    selftest) selftest=1 ;;
    --client) client=$2; shift ;;
    --kog-server-image) image_ref=$2; shift ;;
    --client-setting) extra+=(--client-setting "$2"); shift ;;
    --update-baselines) update=--update-baselines ;;
    --out) out=$2; shift ;;
    *) echo "unknown argument: $1" >&2; exit 2 ;;
  esac
  shift
done

target=journey
build_args=()
server=ddnet
if [ -n "$image_ref" ]; then
  target=journey-kog-server
  build_args=(--build-arg "KOG_SERVER_IMAGE=$image_ref")
  server=kog
fi
tag="kog-journey:$target"
docker build -f "$here/Dockerfile" --target "$target" ${build_args[@]+"${build_args[@]}"} -t "$tag" "$root"

common=(--rm --network none --read-only --tmpfs /tmp:exec,size=2g --shm-size 512m --cap-drop ALL --security-opt no-new-privileges
  --user "$(id -u):$(id -g)")

if [ -n "$selftest" ]; then
  exec docker run "${common[@]}" --entrypoint python3 "$tag" -I -m unittest discover -s /opt/journey/tests
fi

mkdir -p "$out"
mount=ro
[ -n "$update" ] && mount=rw
status=0
for c in $( [ "$client" = both ] && echo "kog ddnet" || echo "$client" ); do
  s=$server
  [ "$c" = ddnet ] && s=ddnet
  docker run "${common[@]}" -v "$out:/out" -v "$here/baselines:/opt/journey/baselines:$mount" "$tag" \
    --client "$c" --server "$s" --out /out $update ${extra[@]+"${extra[@]}"} || status=1
done
exit $status
