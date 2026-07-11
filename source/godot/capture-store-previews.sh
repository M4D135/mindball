#!/usr/bin/env bash
# Génère des répétitions locales aux formats App Store. Les PNG portent un
# bandeau PREVIEW et doivent être remplacés par des captures iOS signées.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PLAN="$ROOT/assets/appstore/store_capture_plan.tsv"
OUTPUT="$ROOT/build-store-previews"
GODOT_BIN="${GODOT:-}"
SKIP_TESTS=false
ONLY=""

usage() {
	printf 'Usage: %s [--skip-tests] [--only ID] [--output DOSSIER]\n' "$(basename "$0")"
}

while [[ $# -gt 0 ]]; do
	case "$1" in
		--skip-tests)
			SKIP_TESTS=true
			shift
			;;
		--only)
			[[ $# -ge 2 ]] || { usage >&2; exit 2; }
			ONLY="$2"
			shift 2
			;;
		--output)
			[[ $# -ge 2 ]] || { usage >&2; exit 2; }
			OUTPUT="$2"
			shift 2
			;;
		-h|--help)
			usage
			exit 0
			;;
		*)
			printf 'Argument inconnu : %s\n' "$1" >&2
			usage >&2
			exit 2
			;;
	esac
done

if [[ -z "$GODOT_BIN" ]]; then
	for candidate in \
		"$HOME/bin/godot" \
		"$(command -v godot 2>/dev/null || true)" \
		"$(command -v godot4 2>/dev/null || true)" \
		"/Applications/Godot.app/Contents/MacOS/Godot"; do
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
if [[ "$(uname -s)" != "Darwin" || ! -x /usr/bin/sips ]]; then
	printf 'La répétition App Store requiert macOS et /usr/bin/sips.\n' >&2
	exit 2
fi
if [[ ! -s "$PLAN" ]]; then
	printf 'Plan de captures absent : %s\n' "$PLAN" >&2
	exit 2
fi

cd "$ROOT"
if [[ "$SKIP_TESTS" == false ]]; then
	./run-tests.sh
fi

rm -rf "$OUTPUT"
mkdir -p "$OUTPUT/raw-logical" "$OUTPUT/PREVIEW_ONLY" "$OUTPUT/logs"

image_property() {
	local key="$1"
	local path="$2"
	/usr/bin/sips -g "$key" "$path" 2>/dev/null | awk -F': ' -v wanted="$key" '$1 ~ wanted {print $2}' | tail -n 1
}

captured=0
matched=false
while IFS='|' read -r capture_id device orientation logical_w logical_h scale scene; do
	[[ -n "$capture_id" && "${capture_id:0:1}" != "#" ]] || continue
	if [[ -n "$ONLY" && "$capture_id" != "$ONLY" ]]; then
		continue
	fi
	matched=true
	for number in "$logical_w" "$logical_h" "$scale"; do
		[[ "$number" =~ ^[0-9]+$ ]] || { printf 'Valeur invalide dans %s\n' "$capture_id" >&2; exit 1; }
	done
	if [[ "$orientation" == "portrait" ]]; then
		(( logical_h > logical_w )) || { printf 'Orientation incohérente : %s\n' "$capture_id" >&2; exit 1; }
		layout_arg="--portrait"
	elif [[ "$orientation" == "landscape" ]]; then
		(( logical_w > logical_h )) || { printf 'Orientation incohérente : %s\n' "$capture_id" >&2; exit 1; }
		layout_arg="--wide"
	else
		printf 'Orientation inconnue : %s\n' "$orientation" >&2
		exit 1
	fi

	physical_w=$((logical_w * scale))
	physical_h=$((logical_h * scale))
	raw="$OUTPUT/raw-logical/${capture_id}-${logical_w}x${logical_h}.png"
	preview="$OUTPUT/PREVIEW_ONLY/${capture_id}-${physical_w}x${physical_h}.png"
	log="$OUTPUT/logs/${capture_id}.log"

	printf 'CAPTURE %s · %s · %dx%d points → %dx%d px\n' "$capture_id" "$scene" "$logical_w" "$logical_h" "$physical_w" "$physical_h"
	"$GODOT_BIN" \
		--path "$ROOT" \
		--rendering-method mobile \
		--resolution "${logical_w}x${logical_h}" \
		--position 0,0 \
		--log-file "$log" \
		-- \
		--store-capture \
		"--store-shot=$scene" \
		--capture-rehearsal \
		--shot \
		"$layout_arg" \
		--touch-ui \
		--quality-strong \
		--no-attract \
		--shotwait=1.8 \
		"--shotpath=$raw"

	grep -q "STORE_CAPTURE_READY scene=$scene rehearsal=true" "$log"
	grep -q 'SHOT_OK' "$log"
	if grep -q '^ERROR:' "$log"; then
		printf 'Erreur Godot pendant %s : %s\n' "$capture_id" "$log" >&2
		exit 1
	fi
	[[ "$(image_property pixelWidth "$raw")" == "$logical_w" ]]
	[[ "$(image_property pixelHeight "$raw")" == "$logical_h" ]]
	[[ "$(image_property hasAlpha "$raw")" == "no" ]]
	/usr/bin/sips -z "$physical_h" "$physical_w" "$raw" --out "$preview" >/dev/null
	[[ "$(image_property pixelWidth "$preview")" == "$physical_w" ]]
	[[ "$(image_property pixelHeight "$preview")" == "$physical_h" ]]
	[[ "$(image_property hasAlpha "$preview")" == "no" ]]
	captured=$((captured + 1))
done < "$PLAN"

if [[ "$matched" != true || "$captured" -eq 0 ]]; then
	printf 'Aucune capture ne correspond à --only %s\n' "$ONLY" >&2
	exit 1
fi

printf '%s\n' \
	'APERÇUS LOCAUX UNIQUEMENT — NE PAS ENVOYER À APP STORE CONNECT.' \
	'Chaque image doit être remplacée par une capture de la vraie app iOS/iPadOS signée.' \
	> "$OUTPUT/PREVIEW_ONLY/README.txt"

printf '\n✅ %d répétition(s) générée(s) et vérifiée(s) : %s\n' "$captured" "$OUTPUT/PREVIEW_ONLY"
