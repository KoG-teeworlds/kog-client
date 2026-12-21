#!/usr/bin/env bash
# Runs the libFuzzer targets of src/test/fuzz for a bounded time (docs/FUZZING.md). CI only: it is meant for a build made
# with -DKOG_FUZZ=ON, and a fuzz run on a laptop is not what this is for.
#
# Usage: scripts/kog/fuzz.sh <build directory> <seconds per target> <work directory> [target...]
#
# The work directory keeps the grown corpus (cache it between runs) and the crashes. A crash is minimised and left in
# <work>/crashes/<target>/; the exit code is 1 if any target crashed, hung or ran out of memory.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
build="${1:?usage: fuzz.sh <build directory> <seconds per target> <work directory> [target...]}"
seconds="${2:?seconds per target}"
work="${3:?work directory}"
shift 3
targets=("$@")
if [ ${#targets[@]} -eq 0 ]; then
	for binary in "$build"/fuzz_*; do
		[ -x "$binary" ] && targets+=("${binary##*/fuzz_}")
	done
fi
[ ${#targets[@]} -gt 0 ] || { echo "no fuzz targets in $build" >&2; exit 2; }

export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=1:strict_string_checks=1:detect_stack_use_after_return=1}"
export UBSAN_OPTIONS="${UBSAN_OPTIONS:-print_stacktrace=1:halt_on_error=1}"

# a hung or runaway input ends as a reproducer after 10 s instead of the 20 minutes libFuzzer allows by default
limits=(-timeout=10 -rss_limit_mb=2048)
minimise_seconds=60

failed=0
for target in "${targets[@]}"; do
	binary="$build/fuzz_$target"
	seeds="$root/src/test/fuzz/corpus/$target"
	dict="$root/src/test/fuzz/$target.dict"
	corpus="$work/corpus/$target"
	crashes="$work/crashes/$target"
	mkdir -p "$corpus" "$crashes"
	args=(-max_total_time="$seconds" "${limits[@]}" -max_len=65536 -artifact_prefix="$crashes/" -print_final_stats=1)
	[ -f "$dict" ] && args+=(-dict="$dict")
	echo "::group::fuzz $target ($seconds s)"
	if ! "$binary" "${args[@]}" "$corpus" "$seeds"; then
		failed=1
		for crash in "$crashes"/crash-* "$crashes"/timeout-* "$crashes"/oom-* "$crashes"/leak-*; do
			[ -f "$crash" ] || continue
			# the smallest input that still fails is the reproducer; the original stays next to it
			"$binary" -minimize_crash=1 -runs=20000 -max_total_time="$minimise_seconds" "${limits[@]}" -exact_artifact_path="$crash.min" "$crash" >/dev/null 2>&1 || true
			echo "reproducer: $crash ($(wc -c <"$crash") bytes), minimised: $crash.min"
		done
	fi
	echo "::endgroup::"
done
exit "$failed"
