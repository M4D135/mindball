#!/usr/bin/env bash
# Recette reproductible du vrai paquet Linux Ricochey, dans un HOME et un X11 isolés.
set -euo pipefail

ORIGINAL_ARGS=("$@")
APP=""
OUTPUT=""
SIZE="1280x720"
SETTLE_SECONDS="7"
RUN_RESUME=true

usage() {
	printf 'Usage: %s --app /chemin/Ricochey --output /chemin/preuves [--size 1280x720] [--settle-seconds 7] [--skip-resume]\n' "$(basename "$0")"
}

while [[ $# -gt 0 ]]; do
	case "$1" in
		--app) APP="${2:-}"; shift 2 ;;
		--output) OUTPUT="${2:-}"; shift 2 ;;
		--size) SIZE="${2:-}"; shift 2 ;;
		--settle-seconds) SETTLE_SECONDS="${2:-}"; shift 2 ;;
		--skip-resume) RUN_RESUME=false; shift ;;
		-h|--help) usage; exit 0 ;;
		*) printf 'Argument inconnu : %s\n' "$1" >&2; usage >&2; exit 2 ;;
	esac
done

if [[ -z "$APP" || -z "$OUTPUT" ]]; then
	usage >&2
	exit 2
fi
if [[ ! "$SIZE" =~ ^([0-9]+)x([0-9]+)$ ]]; then
	printf 'Format de taille invalide : %s\n' "$SIZE" >&2
	exit 2
fi
WIDTH="${BASH_REMATCH[1]}"
HEIGHT="${BASH_REMATCH[2]}"
if [[ ! "$SETTLE_SECONDS" =~ ^[0-9]+$ ]]; then
	printf 'Délai invalide : %s\n' "$SETTLE_SECONDS" >&2
	exit 2
fi
if (( WIDTH < 640 || HEIGHT < 360 || SETTLE_SECONDS > 30 )); then
	printf 'Taille minimale 640x360 ; attente comprise entre 0 et 30 secondes.\n' >&2
	exit 2
fi
if [[ ! -x "$APP" ]]; then
	printf 'Binaire Linux absent ou non exécutable : %s\n' "$APP" >&2
	exit 2
fi

if [[ "${RICOCHEY_QA_INSIDE_XVFB:-0}" != "1" ]]; then
	command -v xvfb-run >/dev/null || { printf 'Dépendance absente : xvfb-run\n' >&2; exit 2; }
	exec env RICOCHEY_QA_INSIDE_XVFB=1 xvfb-run -a -s "-screen 0 ${SIZE}x24 -nolisten tcp -ac" "$0" "${ORIGINAL_ARGS[@]}"
fi

for dependency in xdotool ffmpeg ffprobe jq find; do
	command -v "$dependency" >/dev/null || { printf 'Dépendance absente : %s\n' "$dependency" >&2; exit 2; }
done
if [[ -e "$OUTPUT" ]] && find "$OUTPUT" -mindepth 1 -print -quit 2>/dev/null | grep -q .; then
	printf 'Le dossier de preuves doit être neuf ou vide : %s\n' "$OUTPUT" >&2
	exit 2
fi
mkdir -p "$OUTPUT"
OUTPUT="$(cd "$OUTPUT" && pwd)"
APP="$(cd "$(dirname "$APP")" && pwd)/$(basename "$APP")"

PROFILE="$OUTPUT/profile"
export HOME="$PROFILE/home"
export XDG_DATA_HOME="$PROFILE/xdg-data"
export XDG_CONFIG_HOME="$PROFILE/xdg-config"
export XDG_CACHE_HOME="$PROFILE/xdg-cache"
mkdir -p "$HOME" "$XDG_DATA_HOME" "$XDG_CONFIG_HOME" "$XDG_CACHE_HOME"

APP_PID=""
WINDOW_ID=""
cleanup() {
	if [[ -n "$APP_PID" ]] && kill -0 "$APP_PID" 2>/dev/null; then
		kill "$APP_PID" 2>/dev/null || true
		wait "$APP_PID" 2>/dev/null || true
	fi
}
trap cleanup EXIT INT TERM

start_app() {
	local log="$1"
	local stdio="${log%.log}.stdio.log"
	"$APP" --verbose --log-file "$log" --windowed --resolution "$SIZE" --position 0,0 --no-attract >"$stdio" 2>&1 </dev/null &
	APP_PID=$!
	WINDOW_ID=""
	for _attempt in $(seq 1 120); do
		if ! kill -0 "$APP_PID" 2>/dev/null; then
			printf 'Ricochey a quitté avant de créer sa fenêtre. Voir %s\n' "$log" >&2
			return 1
		fi
		WINDOW_ID="$(xdotool search --onlyvisible --pid "$APP_PID" --name '^Ricochey$' 2>/dev/null | tail -1 || true)"
		[[ -n "$WINDOW_ID" ]] && break
		sleep 0.25
	done
	if [[ -z "$WINDOW_ID" ]]; then
		printf 'Fenêtre Ricochey introuvable. Voir %s\n' "$log" >&2
		return 1
	fi
	sleep "$SETTLE_SECONDS"
}

stop_app() {
	if [[ -n "$APP_PID" ]] && kill -0 "$APP_PID" 2>/dev/null; then
		kill "$APP_PID" 2>/dev/null || true
		wait "$APP_PID" 2>/dev/null || true
	fi
	APP_PID=""
	WINDOW_ID=""
}

focus_window() {
	xdotool windowfocus --sync "$WINDOW_ID"
	local focused
	focused="$(xdotool getwindowfocus 2>/dev/null || true)"
	if [[ "$focused" != "$WINDOW_ID" ]]; then
		printf 'Focus X11 incorrect : attendu %s, obtenu %s\n' "$WINDOW_ID" "$focused" >&2
		return 1
	fi
}

press_key() {
	focus_window
	sleep 0.1
	xdotool keydown "$1"
	sleep 0.18
	xdotool keyup "$1"
	sleep 0.1
}

capture() {
	local name="$1"
	local path="$OUTPUT/$name.png"
	kill -0 "$APP_PID" 2>/dev/null || { printf 'Ricochey a quitté avant %s.\n' "$name" >&2; return 1; }
	ffmpeg -nostdin -hide_banner -loglevel error -f x11grab -video_size "$SIZE" -i "${DISPLAY}+0,0" -frames:v 1 -y "$path"
	local dimensions
	dimensions="$(ffprobe -v error -select_streams v:0 -show_entries stream=width,height -of csv=s=x:p=0 "$path")"
	[[ "$dimensions" == "$SIZE" ]] || { printf 'Capture %s invalide : %s\n' "$name" "$dimensions" >&2; return 1; }
}

find_userdata_file() {
	local name="$1"
	find "$XDG_DATA_HOME" -type f -name "$name" -print -quit
}

layout_matches() {
	local expected="$1"
	local settings
	settings="$(find_userdata_file ricochey_local_settings.json)"
	[[ -n "$settings" ]] && jq -e --arg layout "$expected" '.layout_override == $layout' "$settings" >/dev/null 2>&1
}

wait_for_layout() {
	local expected="$1"
	for _attempt in $(seq 1 24); do
		layout_matches "$expected" && return 0
		sleep 0.25
	done
	return 1
}

ensure_layout_toggle() {
	local expected="$1"
	layout_matches "$expected" && return 0
	for _attempt in 1 2 3; do
		press_key d
		wait_for_layout "$expected" && return 0
	done
	printf 'D n’a pas enregistré le format %s.\n' "$expected" >&2
	return 1
}

wait_for_active_checkpoint() {
	for _attempt in $(seq 1 24); do
		local checkpoint
		checkpoint="$(find_userdata_file ricochey_run_checkpoint.json)"
		if [[ -n "$checkpoint" ]] && jq -e '.status == "active" and (.run_id | type == "string" and length > 0)' "$checkpoint" >/dev/null 2>&1; then
			return 0
		fi
		sleep 0.25
	done
	return 1
}

ensure_episode_started() {
	for _attempt in 1 2 3; do
		press_key 1
		wait_for_active_checkpoint && return 0
	done
	printf 'Épisode 1 non démarré après trois tentatives focalisées.\n' >&2
	return 1
}

wait_for_metric() {
	local key="$1"
	local minimum="$2"
	for _attempt in $(seq 1 24); do
		local metrics
		metrics="$(find_userdata_file ricochey_onboarding_metrics.json)"
		if [[ -n "$metrics" ]] && jq -e --arg key "$key" --argjson minimum "$minimum" '(.first_minute[$key] // 0) >= $minimum' "$metrics" >/dev/null 2>&1; then
			return 0
		fi
		sleep 0.25
	done
	return 1
}

metric_reached() {
	local key="$1"
	local minimum="$2"
	local metrics
	metrics="$(find_userdata_file ricochey_onboarding_metrics.json)"
	[[ -n "$metrics" ]] && jq -e --arg key "$key" --argjson minimum "$minimum" '(.first_minute[$key] // 0) >= $minimum' "$metrics" >/dev/null 2>&1
}

ensure_metric_key() {
	local key="$1"
	local minimum="$2"
	local input_key="$3"
	metric_reached "$key" "$minimum" && return 0
	for _attempt in 1 2 3; do
		press_key "$input_key"
		wait_for_metric "$key" "$minimum" && return 0
	done
	printf 'La touche %s n’a pas produit la métrique %s>=%s.\n' "$input_key" "$key" "$minimum" >&2
	return 1
}

assert_clean_log() {
	local log="$1"
	if [[ ! -s "$log" ]]; then
		printf 'Journal absent ou vide : %s\n' "$log" >&2
		return 1
	fi
	if grep -q '^ERROR:' "$log"; then
		printf 'Erreur Godot dans %s :\n' "$log" >&2
		grep '^ERROR:' "$log" >&2
		return 1
	fi
}

assert_clean_session_logs() {
	local log="$1"
	assert_clean_log "$log"
	assert_clean_log "${log%.log}.stdio.log"
}

MAIN_LOG="$OUTPUT/ricochey-main.log"
start_app "$MAIN_LOG"
capture "01-title-ready"
EXPECTED_LAYOUT="portrait"
(( HEIGHT > WIDTH )) && EXPECTED_LAYOUT="wide"
ensure_layout_toggle "$EXPECTED_LAYOUT"
# Le JSON est écrit avant la fin de la reconstruction du champ et des shaders.
# Laisser cette opération se terminer avant la prochaine frappe évite une touche perdue.
sleep 3
ensure_episode_started
ensure_metric_key launches 1 space
capture "02-after-d-launched"
press_key q
sleep 0.35
ensure_metric_key boosts 1 s
capture "03-after-q-s"
press_key p
sleep 0.5
capture "04-paused"

SETTINGS="$(find_userdata_file ricochey_local_settings.json)"
METRICS="$(find_userdata_file ricochey_onboarding_metrics.json)"
CHECKPOINT="$(find_userdata_file ricochey_run_checkpoint.json)"
for required in "$SETTINGS" "$METRICS" "$CHECKPOINT"; do
	[[ -n "$required" && -s "$required" ]] || { printf 'État local obligatoire absent après le smoke test.\n' >&2; exit 1; }
done
jq -e --arg layout "$EXPECTED_LAYOUT" '.layout_override == $layout' "$SETTINGS" >/dev/null
jq -e '(.first_minute.launches // 0) >= 1 and (.first_minute.boosts // 0) >= 1' "$METRICS" >/dev/null
jq -e '.status == "active" and (.run_id | type == "string" and length > 0)' "$CHECKPOINT" >/dev/null
RUN_ID="$(jq -r '.run_id' "$CHECKPOINT")"
assert_clean_session_logs "$MAIN_LOG"
stop_app

RESUME_OK=false
if [[ "$RUN_RESUME" == true ]]; then
	RESUME_LOG="$OUTPUT/ricochey-resume.log"
	start_app "$RESUME_LOG"
	capture "05-restart-title"
	ensure_metric_key runs 2 c
	sleep 0.5
	capture "06-resumed"
	CHECKPOINT="$(find_userdata_file ricochey_run_checkpoint.json)"
	[[ "$(jq -r '.run_id' "$CHECKPOINT")" == "$RUN_ID" ]] || { printf 'La reprise a changé de run id.\n' >&2; exit 1; }
	assert_clean_session_logs "$RESUME_LOG"
	RESUME_OK=true
	stop_app
fi

jq -n \
	--arg app "$APP" \
	--arg size "$SIZE" \
	--arg layout "$EXPECTED_LAYOUT" \
	--arg run_id "$RUN_ID" \
	--argjson launches "$(jq '.first_minute.launches' "$METRICS")" \
	--argjson boosts "$(jq '.first_minute.boosts' "$METRICS")" \
	--argjson resume "$RESUME_OK" \
	'{status:"PASS", app:$app, viewport:$size, layout_after_d:$layout, run_id:$run_id, launches:$launches, boosts:$boosts, resume:$resume}' \
	> "$OUTPUT/result.json"

printf 'DESKTOP_NATIVE_QA_OK %s\n' "$OUTPUT"
