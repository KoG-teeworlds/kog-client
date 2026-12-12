#!/usr/bin/env bash
set -euo pipefail
set +x

# Pushes a cask that make_cask.py wrote to the branch bump/<channel>-<build> of the tap. The tap's own workflow checks it
# against the signed manifest and fast-forwards main (docs/HOMEBREW.md, section 4). Never pushes main, never forces.
# usage: push_cask.sh CHANNEL VERSION CASKFILE
# env: TAP_DEPLOY_KEY (a private key with write access to the tap only), RUN_URL for the commit message;
#      KOG_TAP_REMOTE replaces the remote for tests and then no key is used
channel=${1:?channel}
version=${2:?version}
cask=${3:?cask file}
case "$channel" in canary | dev) ;; *) echo "only canary and dev are pushed by this script" >&2; exit 2 ;; esac
[[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+-${channel}\.[0-9]+$ ]] || { echo "not a $channel version: $version" >&2; exit 2; }
name="kog-client@$channel.rb"
[ "$(basename "$cask")" = "$name" ] || { echo "the cask file must be called $name" >&2; exit 2; }
grep -qx "  version \"$version\"" "$cask" || { echo "the cask is not of version $version" >&2; exit 1; }

umask 077
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
if [ -n "${KOG_TAP_REMOTE:-}" ]; then
  remote=$KOG_TAP_REMOTE
else
  [ -n "${TAP_DEPLOY_KEY:-}" ] || { echo "TAP_DEPLOY_KEY is empty" >&2; exit 1; }
  printf '%s\n' "$TAP_DEPLOY_KEY" > "$work/deploy_key"
  echo "github.com ssh-ed25519 AAAAC3NzaC1lZDI1NTE5AAAAIOMqqnkVzrm0SdG6UOoqKLsabgH5C9okWi0dh2l9GKJl" > "$work/known_hosts"
  export GIT_SSH_COMMAND="ssh -i $work/deploy_key -o IdentitiesOnly=yes -o StrictHostKeyChecking=yes -o UserKnownHostsFile=$work/known_hosts"
  remote="git@github.com:${KOG_TAP_REPO:-KoG-teeworlds/homebrew-kog}.git"
fi

branch="bump/$channel-${version##*.}"
git clone --quiet --depth 1 --branch main "$remote" "$work/tap"
mkdir -p "$work/tap/Casks"
cp "$cask" "$work/tap/Casks/$name"
git -C "$work/tap" add "Casks/$name"
if git -C "$work/tap" diff --cached --quiet; then
  echo "main of the tap has this cask already"
  exit 0
fi
git -C "$work/tap" -c user.name=kog-release -c user.email=kog-release@users.noreply.github.com commit --quiet \
  -m "kog-client@$channel $version" -m "run: ${RUN_URL:-by hand}"
git -C "$work/tap" push --quiet origin "HEAD:refs/heads/$branch"
echo "pushed $branch"
