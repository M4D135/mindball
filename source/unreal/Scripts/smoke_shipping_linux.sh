#!/usr/bin/env bash
set -euo pipefail

die()
{
  echo "ERREUR smoke Shipping: $*" >&2
  exit 1
}

require_tool()
{
  command -v "$1" >/dev/null 2>&1 || die "outil requis introuvable: $1"
}

usage()
{
  echo "Usage: $0 --archive DIR --output DIR --display DISPLAY [--seconds N]" >&2
  exit 64
}

ARCHIVE_DIR=""
OUTPUT_DIR=""
DISPLAY_VALUE="${RICOCHEY_SMOKE_DISPLAY:-${DISPLAY:-}}"
SMOKE_DURATION="${RICOCHEY_SMOKE_SECONDS:-20}"
RES_X="${RICOCHEY_SMOKE_RES_X:-3840}"
RES_Y="${RICOCHEY_SMOKE_RES_Y:-2160}"

while (( $# > 0 )); do
  case "$1" in
    --archive)
      (( $# >= 2 )) || usage
      ARCHIVE_DIR="$2"
      shift 2
      ;;
    --output)
      (( $# >= 2 )) || usage
      OUTPUT_DIR="$2"
      shift 2
      ;;
    --display)
      (( $# >= 2 )) || usage
      DISPLAY_VALUE="$2"
      shift 2
      ;;
    --seconds)
      (( $# >= 2 )) || usage
      SMOKE_DURATION="$2"
      shift 2
      ;;
    -h|--help)
      usage
      ;;
    *)
      usage
      ;;
  esac
done

[[ -n "$ARCHIVE_DIR" && -n "$OUTPUT_DIR" && -n "$DISPLAY_VALUE" ]] || usage
[[ "$SMOKE_DURATION" =~ ^[0-9]+$ ]] \
  && (( SMOKE_DURATION >= 10 && SMOKE_DURATION <= 60 )) \
  || die "--seconds doit etre compris entre 10 et 60"
[[ "$RES_X" =~ ^[0-9]+$ && "$RES_Y" =~ ^[0-9]+$ ]] \
  || die "resolution de smoke invalide"
(( RES_X >= 3840 && RES_Y >= 2160 )) \
  || die "le smoke Shipping maitre doit etre au moins 3840x2160"

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "$PROJECT_DIR/Scripts/ricochey_unreal_lock.sh" || exit $?

require_tool setsid
require_tool xdpyinfo
require_tool xdotool
require_tool import
require_tool identify
require_tool awk
require_tool ps

LAUNCHER="$ARCHIVE_DIR/Ricochey.sh"
EXECUTABLE="$ARCHIVE_DIR/Ricochey/Binaries/Linux/Ricochey-Linux-Shipping"
[[ -x "$LAUNCHER" && -x "$EXECUTABLE" ]] \
  || die "archive Shipping invalide: $ARCHIVE_DIR"
[[ ! -e "$OUTPUT_DIR" ]] || die "dossier de preuve deja present: $OUTPUT_DIR"
mkdir -p -- "$OUTPUT_DIR"

xdpyinfo -display "$DISPLAY_VALUE" >/dev/null 2>&1 \
  || die "display X11 inaccessible: $DISPLAY_VALUE"
# Le launcher recoit deja le display explicitement, mais xdotool et import
# consultent DISPLAY. Sans cet export, un appel SSH peut valider :0 avec
# xdpyinfo puis chercher la fenetre sur un display absent ou different.
export DISPLAY="$DISPLAY_VALUE"

STDOUT_LOG="$OUTPUT_DIR/stdout.log"
ENGINE_LOG="$OUTPUT_DIR/RicocheyShipping.log"
SCREENSHOT="$OUTPUT_DIR/ricochey-shipping-4k.png"
METADATA="$OUTPUT_DIR/smoke-metadata.txt"
GAME_PID=""
GAME_PGID=""

group_alive()
{
  [[ -n "$GAME_PGID" ]] && kill -0 -- "-$GAME_PGID" 2>/dev/null
}

stop_game()
{
  local attempt
  if group_alive; then
    kill -TERM -- "-$GAME_PGID" 2>/dev/null || true
    for attempt in {1..10}; do
      group_alive || break
      sleep 1
    done
    if group_alive; then
      kill -KILL -- "-$GAME_PGID" 2>/dev/null || true
    fi
  fi
  if [[ -n "$GAME_PID" ]]; then
    wait "$GAME_PID" 2>/dev/null || true
  fi
  GAME_PID=""
  GAME_PGID=""
}

cleanup()
{
  local status=$?
  trap - EXIT INT TERM
  stop_game
  if declare -F ricochey_unreal_lock_release >/dev/null 2>&1; then
    ricochey_unreal_lock_release
  fi
  exit "$status"
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

STARTED_UTC="$(date -u +%Y-%m-%dT%H:%M:%SZ)"
printf '%s\n' \
  "schema=1" \
  "started_utc=$STARTED_UTC" \
  "display=$DISPLAY_VALUE" \
  "requested_resolution=${RES_X}x${RES_Y}" \
  "window_mode=windowed_force_res" \
  "duration_seconds=$SMOKE_DURATION" \
  > "$METADATA"

if command -v nvidia-smi >/dev/null 2>&1; then
  nvidia-smi --query-gpu=name,driver_version,memory.total \
    --format=csv,noheader > "$OUTPUT_DIR/gpu.txt" || true
fi

(
  cd "$ARCHIVE_DIR"
  exec env DISPLAY="$DISPLAY_VALUE" setsid "$LAUNCHER" \
    -windowed -ForceRes -ResX="$RES_X" -ResY="$RES_Y" -WinX=0 -WinY=0 \
    -vulkan -RicocheyUltra -NoSplash \
    -abslog="$ENGINE_LOG"
) > "$STDOUT_LOG" 2>&1 &
GAME_PID=$!

sleep 1
kill -0 "$GAME_PID" 2>/dev/null \
  || die "le Shipping s'est arrete immediatement; voir $STDOUT_LOG"
GAME_PGID="$(ps -o pgid= -p "$GAME_PID" | tr -d '[:space:]')"
[[ "$GAME_PGID" =~ ^[0-9]+$ ]] || die "groupe de processus Shipping introuvable"

WINDOW_ID=""
WINDOW_DEADLINE=$(( $(date +%s) + 30 ))
while (( $(date +%s) < WINDOW_DEADLINE )); do
  group_alive || die "le Shipping s'est arrete avant l'ouverture de la fenetre"
  while IFS= read -r CANDIDATE_WINDOW; do
    [[ "$CANDIDATE_WINDOW" =~ ^[0-9]+$ ]] || continue
    WINDOW_PID="$(xdotool getwindowpid "$CANDIDATE_WINDOW" 2>/dev/null || true)"
    [[ "$WINDOW_PID" =~ ^[0-9]+$ ]] || continue
    WINDOW_PGID="$(ps -o pgid= -p "$WINDOW_PID" 2>/dev/null | tr -d '[:space:]')"
    if [[ "$WINDOW_PGID" == "$GAME_PGID" ]]; then
      WINDOW_ID="$CANDIDATE_WINDOW"
      break
    fi
  done < <(xdotool search --onlyvisible --name 'Ricochey' 2>/dev/null || true)
  [[ -n "$WINDOW_ID" ]] && break
  sleep 1
done
[[ -n "$WINDOW_ID" ]] || die "fenetre Ricochey Shipping non trouvee en 30 s"

for (( SECOND = 0; SECOND < SMOKE_DURATION; SECOND++ )); do
  group_alive || die "crash/fermeture Shipping pendant le smoke"
  sleep 1
done

WINDOW_GEOMETRY="$(xdotool getwindowgeometry --shell "$WINDOW_ID")"
WINDOW_WIDTH="$(printf '%s\n' "$WINDOW_GEOMETRY" | awk -F= '$1 == "WIDTH" {print $2}')"
WINDOW_HEIGHT="$(printf '%s\n' "$WINDOW_GEOMETRY" | awk -F= '$1 == "HEIGHT" {print $2}')"
[[ "$WINDOW_WIDTH" == "$RES_X" && "$WINDOW_HEIGHT" == "$RES_Y" ]] \
  || die "fenetre non 4K: ${WINDOW_WIDTH:-?}x${WINDOW_HEIGHT:-?}"

import -window "$WINDOW_ID" "$SCREENSHOT"
[[ -s "$SCREENSHOT" ]] || die "capture 4K absente"
read -r IMAGE_WIDTH IMAGE_HEIGHT IMAGE_MEAN IMAGE_STDDEV < <(
  identify -format '%w %h %[fx:mean] %[fx:standard_deviation]\n' "$SCREENSHOT"
)
[[ "$IMAGE_WIDTH" == "$RES_X" && "$IMAGE_HEIGHT" == "$RES_Y" ]] \
  || die "capture non 4K: ${IMAGE_WIDTH}x${IMAGE_HEIGHT}"
awk -v mean="$IMAGE_MEAN" -v deviation="$IMAGE_STDDEV" \
  'BEGIN { exit !(mean > 0.005 && deviation > 0.002) }' \
  || die "capture noire ou uniforme (mean=$IMAGE_MEAN stddev=$IMAGE_STDDEV)"

printf '%s\n' \
  "window_id=$WINDOW_ID" \
  "window_pid=$(xdotool getwindowpid "$WINDOW_ID")" \
  "actual_resolution=${IMAGE_WIDTH}x${IMAGE_HEIGHT}" \
  "image_mean=$IMAGE_MEAN" \
  "image_stddev=$IMAGE_STDDEV" \
  >> "$METADATA"

stop_game

if grep -Eqi \
  "Fatal error|LowLevelFatalError|Segmentation fault|Assertion failed|Out of memory|GPU Crashed|DeviceLost" \
  "$STDOUT_LOG" "$ENGINE_LOG" 2>/dev/null; then
  grep -Ei \
    "Fatal error|LowLevelFatalError|Segmentation fault|Assertion failed|Out of memory|GPU Crashed|DeviceLost" \
    "$STDOUT_LOG" "$ENGINE_LOG" >&2 2>/dev/null || true
  die "signature fatale detectee pendant le smoke Shipping"
fi
if grep -Fq "RICOCHEY_ULTRA_PROFILE_STATUS status=ERROR" \
  "$STDOUT_LOG" "$ENGINE_LOG" 2>/dev/null; then
  die "readback Ultra Shipping en erreur"
fi
if ! grep -Fq "RICOCHEY_ULTRA_PROFILE_STATUS status=OK" \
  "$STDOUT_LOG" "$ENGINE_LOG" 2>/dev/null; then
  die "marqueur de readback Ultra OK absent du Shipping"
fi

printf '%s\n' \
  "finished_utc=$(date -u +%Y-%m-%dT%H:%M:%SZ)" \
  "status=PASS" \
  >> "$METADATA"

if declare -F ricochey_unreal_lock_release >/dev/null 2>&1; then
  ricochey_unreal_lock_release
fi
trap - EXIT INT TERM
echo "Smoke Shipping black-box PASS: $OUTPUT_DIR"
