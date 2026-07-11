#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
GODOT_BIN="${GODOT:-/Applications/Godot.app/Contents/MacOS/Godot}"
REMOTE="${RICOCHEY_WEB_REMOTE:-ddd@vps-8c0a93cf.vps.ovh.net:/srv/ricochey.estrasse.fr/public/}"
URL="${RICOCHEY_WEB_URL:-https://ricochey.estrasse.fr/}"
SSH_KEY="${RICOCHEY_WEB_SSH_KEY:-$HOME/.ssh/id_ed25519_codex_david_pc}"
RSYNC_SSH="${RICOCHEY_WEB_RSYNC_SSH:-ssh -i $SSH_KEY -o IdentitiesOnly=yes}"
NO_BUILD=0

for arg in "$@"; do
	case "$arg" in
		--no-build)
			NO_BUILD=1
			;;
		*)
			echo "usage: $0 [--no-build]" >&2
			exit 2
			;;
	esac
done

cd "$ROOT"

if [[ "$NO_BUILD" -eq 0 ]]; then
	"$GODOT_BIN" --headless --path "$ROOT" --export-release Web "$ROOT/build-web/index.html"
fi
if [[ -d "$ROOT/web-extra" ]]; then
	rsync -a "$ROOT/web-extra/" "$ROOT/build-web/"
fi
"$ROOT/verify-admin-artifact.sh" public "$ROOT/build-web/index.pck"
mkdir -p "$ROOT/build-web/site"
rsync -a \
	"$ROOT/assets/appstore/ricochey_title_wide.png" \
	"$ROOT/assets/appstore/ricochey_title_portrait.png" \
	"$ROOT/build-web/site/"

DOWNLOADS="$ROOT/build-web/downloads"
mkdir -p "$DOWNLOADS"
if [[ -d "$ROOT/build-macos/Ricochey.app" ]]; then
	ditto -c -k --sequesterRsrc --keepParent "$ROOT/build-macos/Ricochey.app" "$DOWNLOADS/ricochey-macos.zip"
fi
if [[ -x "$ROOT/build/ricochey.x86_64" ]]; then
	tmp_linux="$(mktemp -d)"
	mkdir -p "$tmp_linux/Ricochey-linux-x86_64"
	cp "$ROOT/build/ricochey.x86_64" "$tmp_linux/Ricochey-linux-x86_64/Ricochey.x86_64"
	chmod +x "$tmp_linux/Ricochey-linux-x86_64/Ricochey.x86_64"
	printf "Ricochey Linux x86_64\nLancez ./Ricochey.x86_64\n" > "$tmp_linux/Ricochey-linux-x86_64/README.txt"
	ditto -c -k "$tmp_linux/Ricochey-linux-x86_64" "$DOWNLOADS/ricochey-linux-x86_64.zip"
	rm -rf "$tmp_linux"
fi
if [[ -f "$ROOT/build/windows/Ricochey.exe" ]]; then
	tmp_windows="$(mktemp -d)"
	mkdir -p "$tmp_windows/Ricochey-windows-x86_64"
	cp "$ROOT/build/windows/Ricochey.exe" "$tmp_windows/Ricochey-windows-x86_64/Ricochey.exe"
	if [[ -f "$ROOT/build/windows/Ricochey.pck" ]]; then
		cp "$ROOT/build/windows/Ricochey.pck" "$tmp_windows/Ricochey-windows-x86_64/Ricochey.pck"
	fi
	printf "Ricochey Windows x86_64\nLancez Ricochey.exe\n" > "$tmp_windows/Ricochey-windows-x86_64/README.txt"
	ditto -c -k "$tmp_windows/Ricochey-windows-x86_64" "$DOWNLOADS/ricochey-windows-x86_64.zip"
	rm -rf "$tmp_windows"
fi

rsync -az --delete -e "$RSYNC_SSH" --rsync-path="sudo rsync" "$ROOT/build-web/" "$REMOTE"

local_hash="$(shasum -a 256 "$ROOT/build-web/index.pck" | awk '{print $1}')"
remote_hash="$(curl -fsSL "${URL%/}/index.pck" | shasum -a 256 | awk '{print $1}')"

echo "local index.pck  $local_hash"
echo "remote index.pck $remote_hash"

if [[ "$local_hash" != "$remote_hash" ]]; then
	echo "remote hash mismatch" >&2
	exit 1
fi

curl -fsSI "$URL" | sed -n '1,8p'
