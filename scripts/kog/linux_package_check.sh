#!/usr/bin/env bash
# usage: linux_package_check.sh BINARY [MAX_GLIBC]
# Fails when the Linux client needs a shared library that is not on the list below, has an absolute RPATH or needs a newer glibc
# than MAX_GLIBC (default 2.35, Ubuntu 22.04). Keep the list in step with docs/LINUX.md.
set -euo pipefail

bin=${1:?binary}
max_glibc=${2:-2.35}

# glibc, which every distribution has
allowed=(libc.so.6 libm.so.6 libdl.so.2 libpthread.so.0 librt.so.1 ld-linux-x86-64.so.2)
# system libraries that are not linked in: the documented runtime packages
allowed+=(libSDL2-2.0.so.0 libcurl.so.4 libfreetype.so.6 libGL.so.1 libvulkan.so.1 libnotify.so.4 libgobject-2.0.so.0)

status=0
dynamic=$(readelf -d "$bin")

while read -r lib; do
  [ -n "$lib" ] || continue
  if ! printf '%s\n' "${allowed[@]}" | grep -qxF "$lib"; then
    echo "unexpected shared library: $lib" >&2
    status=1
  fi
done < <(sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p' <<< "$dynamic")

if rpath=$(grep -E '\((RPATH|RUNPATH)\)' <<< "$dynamic"); then
  echo "unexpected RPATH/RUNPATH: $rpath" >&2
  status=1
fi

highest=$(objdump -T "$bin" | grep -o 'GLIBC_[0-9][0-9.]*' | sed 's/GLIBC_//' | sort -uV | tail -n 1)
if [ -n "$highest" ] && [ "$(printf '%s\n%s\n' "$highest" "$max_glibc" | sort -V | tail -n 1)" != "$max_glibc" ]; then
  echo "needs glibc $highest, the limit is $max_glibc" >&2
  status=1
fi

# Hardening of the release binary (CMakeLists.txt, SECURITY_COMPILER_FLAGS): a flag that silently stops applying must fail here.
headers=$(readelf -lW "$bin")
symbols=$(readelf -sW "$bin")
check_hardening() {
  local what=$1 ok=$2
  if [ "$ok" = yes ]; then
    echo "hardening: $what: yes"
  else
    echo "hardening: $what: MISSING" >&2
    status=1
  fi
}
yes_if() { if "$@" >/dev/null 2>&1; then echo yes; else echo no; fi; }
check_hardening "position independent executable" "$(yes_if grep -Eq 'FLAGS_1.*PIE' <<< "$dynamic")"
check_hardening "full RELRO (read-only GOT, bound at start)" "$(if grep -q GNU_RELRO <<< "$headers" && grep -Eq 'BIND_NOW|FLAGS_1.*NOW' <<< "$dynamic"; then echo yes; else echo no; fi)"
check_hardening "stack is not executable" "$(yes_if grep -Eq 'GNU_STACK.* RW +0x' <<< "$headers")"
check_hardening "stack protector" "$(yes_if grep -q '__stack_chk_fail' <<< "$symbols")"
check_hardening "fortified libc calls" "$(yes_if grep -Eq '__[a-z_0-9]+_chk' <<< "$symbols")"

echo "needed libraries:"
sed -n 's/.*(NEEDED).*\[\(.*\)\]/  \1/p' <<< "$dynamic"
echo "highest glibc symbol version: ${highest:-none}"
[ "$status" -eq 0 ] && echo "linux package check: ok" || echo "linux package check: FAILED" >&2
exit $status
