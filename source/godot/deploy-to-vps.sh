#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
GODOT_BIN="${GODOT:-/Applications/Godot.app/Contents/MacOS/Godot}"
REMOTE="${RICOCHEY_WEB_REMOTE:-ddd@57.131.41.21:/srv/ricochey.estrasse.fr/public/}"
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
