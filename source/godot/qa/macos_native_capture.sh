#!/usr/bin/env bash
# Capture le vrai paquet macOS Release sur Metal dans quatre formats, sans toucher au profil joueur.
set -euo pipefail

APP=""
OUTPUT=""
SHOT_WAIT="4"

usage() {
	printf 'Usage: %s --app /chemin/Ricochey.app --output /chemin/preuves [--shot-wait 4]\n' "$(basename "$0")"
}

while [[ $# -gt 0 ]]; do
	case "$1" in
		--app) APP="${2:-}"; shift 2 ;;
		--output) OUTPUT="${2:-}"; shift 2 ;;
		--shot-wait) SHOT_WAIT="${2:-}"; shift 2 ;;
		-h|--help) usage; exit 0 ;;
		*) printf 'Argument inconnu : %s\n' "$1" >&2; usage >&2; exit 2 ;;
	esac
done

if [[ "$(uname -s)" != "Darwin" ]]; then
	printf 'Cette recette requiert macOS.\n' >&2
	exit 2
fi
if [[ -z "$APP" || -z "$OUTPUT" || ! "$SHOT_WAIT" =~ ^[0-9]+$ ]]; then
	usage >&2
	exit 2
fi
if (( SHOT_WAIT < 2 || SHOT_WAIT > 20 )); then
	printf 'Le délai de capture doit être compris entre 2 et 20 secondes.\n' >&2
	exit 2
fi
if [[ ! -d "$APP" || ! -x "$APP/Contents/MacOS/Ricochey" ]]; then
	printf 'Bundle Ricochey absent ou invalide : %s\n' "$APP" >&2
	exit 2
fi
for dependency in /usr/bin/lipo /usr/bin/sips /usr/bin/awk /usr/bin/grep; do
	[[ -x "$dependency" ]] || { printf 'Dépendance absente : %s\n' "$dependency" >&2; exit 2; }
done
if [[ -e "$OUTPUT" ]] && find "$OUTPUT" -mindepth 1 -print -quit 2>/dev/null | grep -q .; then
	printf 'Le dossier de preuves doit être neuf ou vide : %s\n' "$OUTPUT" >&2
	exit 2
fi

mkdir -p "$OUTPUT"
OUTPUT="$(cd "$OUTPUT" && pwd)"
APP="$(cd "$(dirname "$APP")" && pwd)/$(basename "$APP")"
BINARY="$APP/Contents/MacOS/Ricochey"
/usr/bin/lipo "$BINARY" -verify_arch arm64 x86_64
printf 'size\tlogical_w\tlogical_h\tpixel_w\tpixel_h\tscale\tstatus\tlog\n' > "$OUTPUT/result.tsv"

run_capture() {
	local size="$1"
	local width="${size%x*}"
	local height="${size#*x}"
	local tag="${width}x${height}"
	local root="$OUTPUT/$tag"
	local home="$root/home"
	local tmp="$root/tmp"
	local shot="$root/title.png"
	local log="$root/ricochey.log"
	local stdio="$root/ricochey.stdio.log"
	mkdir -p "$home" "$tmp"

	env HOME="$home" CFFIXED_USER_HOME="$home" TMPDIR="$tmp" \
		"$BINARY" --verbose --log-file "$log" --windowed --resolution "$size" --position 80,80 -- \
		--windowed --no-attract --shot --title "--shotwait=$SHOT_WAIT" "--shotpath=$shot" \
		>"$stdio" 2>&1 &
	local pid=$!
	local finished=false
	local attempt
	for ((attempt = 0; attempt < 120; attempt++)); do
		if ! kill -0 "$pid" 2>/dev/null; then
			finished=true
			break
		fi
		sleep 0.5
	done
	if [[ "$finished" != true ]]; then
		kill "$pid" 2>/dev/null || true
		wait "$pid" 2>/dev/null || true
		printf 'Capture macOS bloquée après 60 s : %s\n' "$size" >&2
		return 1
	fi
	if ! wait "$pid"; then
		printf 'Ricochey a quitté en erreur pour %s.\n' "$size" >&2
		return 1
	fi
	[[ -s "$shot" && -s "$log" ]] || { printf 'Preuve absente pour %s.\n' "$size" >&2; return 1; }
	/usr/bin/grep -q 'SHOT_OK' "$log"
	/usr/bin/grep -Eq 'Metal [0-9].*Using Device' "$log"
	if /usr/bin/grep -Eq '(^|[[:space:]])(SCRIPT )?ERROR:' "$log" "$stdio"; then
		/usr/bin/grep -E '(^|[[:space:]])(SCRIPT )?ERROR:' "$log" "$stdio" >&2
		return 1
	fi

	local pixel_w
	local pixel_h
	pixel_w="$(/usr/bin/sips -g pixelWidth "$shot" | /usr/bin/awk '/pixelWidth:/{print $2}')"
	pixel_h="$(/usr/bin/sips -g pixelHeight "$shot" | /usr/bin/awk '/pixelHeight:/{print $2}')"
	[[ "$pixel_w" =~ ^[0-9]+$ && "$pixel_h" =~ ^[0-9]+$ ]] || { printf 'Dimensions PNG illisibles : %s\n' "$shot" >&2; return 1; }
	(( pixel_w % width == 0 && pixel_h % height == 0 )) || { printf 'Échelle non entière pour %s : %sx%s\n' "$size" "$pixel_w" "$pixel_h" >&2; return 1; }
	local scale_x=$((pixel_w / width))
	local scale_y=$((pixel_h / height))
	(( scale_x == scale_y && (scale_x == 1 || scale_x == 2) )) || { printf 'Échelle macOS inattendue pour %s : %sx%s\n' "$size" "$scale_x" "$scale_y" >&2; return 1; }
	printf '%s\t%s\t%s\t%s\t%s\t%s\tPASS\t%s\n' "$size" "$width" "$height" "$pixel_w" "$pixel_h" "$scale_x" "$log" >> "$OUTPUT/result.tsv"
}

for size in 800x600 720x1280 1280x720 2560x1080; do
	run_capture "$size"
done

printf 'MACOS_NATIVE_CAPTURE_OK %s\n' "$OUTPUT"
