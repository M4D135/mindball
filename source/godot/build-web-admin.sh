#!/usr/bin/env bash
# Construit la maquette Web locale contenant les outils admin, jamais déployée.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
GODOT_BIN="${GODOT:-}"
SKIP_TESTS=false

for arg in "$@"; do
	case "$arg" in
		--skip-tests) SKIP_TESTS=true ;;
		-h|--help)
			printf 'Usage: %s [--skip-tests]\n' "$(basename "$0")"
			exit 0
			;;
		*) printf 'Argument inconnu : %s\n' "$arg" >&2; exit 2 ;;
	esac
done

if [[ -z "$GODOT_BIN" ]]; then
	for candidate in "$HOME/bin/godot" "$(command -v godot 2>/dev/null || true)" "$(command -v godot4 2>/dev/null || true)" "/Applications/Godot.app/Contents/MacOS/Godot"; do
		if [[ -n "$candidate" && -x "$candidate" ]]; then
			GODOT_BIN="$candidate"
			break
		fi
	done
fi
if [[ -z "$GODOT_BIN" || ! -x "$GODOT_BIN" ]]; then
	printf 'Godot introuvable. Définis GODOT=/chemin/vers/Godot.\n' >&2
	exit 2
fi

cd "$ROOT"
if [[ "$SKIP_TESTS" == false ]]; then
	./run-tests.sh
fi

mkdir -p "$ROOT/build-web-admin"
"$GODOT_BIN" --headless --quiet --path "$ROOT" --export-release "Web Admin" "$ROOT/build-web-admin/index.html"
rsync -a "$ROOT/web-extra/" "$ROOT/build-web-admin/"
mkdir -p "$ROOT/build-web-admin/site"
rsync -a \
	"$ROOT/assets/appstore/ricochey_title_wide.png" \
	"$ROOT/assets/appstore/ricochey_title_portrait.png" \
	"$ROOT/build-web-admin/site/"
"$ROOT/verify-admin-artifact.sh" admin "$ROOT/build-web-admin/index.pck"

printf '\n✅ Web Admin local généré : %s\n' "$ROOT/build-web-admin/index.html"
printf 'Servir localement puis ouvrir : http://127.0.0.1:8765/?admin=1\n'
printf 'Dans le jeu : OPTIONS → ADMIN, puis saisir le code développeur.\n'
