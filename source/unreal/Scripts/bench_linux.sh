#!/usr/bin/env bash
# Harnais de performance reproductible pour Ricochey (Linux / RTX 5090).
#
# Le script collecte toutes les resolutions demandees, meme si l'une echoue,
# mais ne rend jamais un faux succes : le code final est non nul si un run est
# incomplet, incoherent, non frais ou hors des seuils de qualification.
#
# Sorties : out/qa/<label>/
#   - logs et VRAM par resolution ;
#   - rapports moteur JSON/CSV frais, renommes sans ambiguite ;
#   - metadata.json, bench_report.md et bench_report.json valides.
#
# Reglages (env) :
#   RICOCHEY_BENCH_RES             liste "LxH ..." (def. 1080p, 1440p, 4K)
#   RICOCHEY_BENCH_SECONDS         fenetre de mesure (def. 60)
#   RICOCHEY_BENCH_WARMUP          warmup exclu (def. 8)
#   RICOCHEY_BENCH_STAGE           stage de depart (def. 1)
#   RICOCHEY_BENCH_STATIC          1 = rester sur le stage (def. 0)
#   RICOCHEY_BENCH_LABEL           nom UNIQUE du dossier de sortie
#   RICOCHEY_BENCH_GATE_RES        resolutions soumises aux seuils (def. 4K)
#   RICOCHEY_BENCH_MIN_AVG_FPS     def. 60
#   RICOCHEY_BENCH_MIN_LOW1_FPS    def. 55
#   RICOCHEY_BENCH_MAX_P99_MS      def. 18.2
#   RICOCHEY_BENCH_MAX_DRIFT_PCT   def. 5.0 (valeur absolue)
#   RICOCHEY_BENCH_MAX_HITCH_PCT   def. 0.1 (comparaison stricte : hitch <)
#   RICOCHEY_BENCH_MAX_VRAM_MIB    def. 28672
#   RICOCHEY_BENCH_MAX_REJECTED    def. 0
#   RICOCHEY_BENCH_REQUIRE_GPU_TIMING def. 1
#   RICOCHEY_BENCH_REQUIRE_CLEAN_GIT def. 1
#   RICOCHEY_BENCH_GPU_INDEX       GPU nvidia-smi cible (def. 0)
#   UNREAL_ENGINE_ROOT             racine UE 5.8
#
# Pas de `set -e` : un echec sur une resolution ne doit pas empecher les runs
# suivants. Toutes les preconditions et tous les verdicts sont explicites.
set -uo pipefail
export LC_ALL=C

die() {
  echo "ERREUR: $*" >&2
  exit 2
}

is_uint() {
  [[ "$1" =~ ^(0|[1-9][0-9]*)$ ]]
}

is_number() {
  [[ "$1" =~ ^-?([0-9]+([.][0-9]+)?|[.][0-9]+)$ ]]
}

num_ge() {
  awk -v a="$1" -v b="$2" 'BEGIN { exit ((a + 0) >= (b + 0)) ? 0 : 1 }'
}

num_le() {
  awk -v a="$1" -v b="$2" 'BEGIN { exit ((a + 0) <= (b + 0)) ? 0 : 1 }'
}

num_lt() {
  awk -v a="$1" -v b="$2" 'BEGIN { exit ((a + 0) < (b + 0)) ? 0 : 1 }'
}

trim() {
  awk '{$1=$1; print}'
}

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
REPO_DIR="$(cd "$PROJECT_DIR/../.." && pwd)"
ENGINE_ROOT="${UNREAL_ENGINE_ROOT:-$HOME/Applications/UnrealEngine-5.8/UE_5.8}"
EDITOR="$ENGINE_ROOT/Engine/Binaries/Linux/UnrealEditor"
UPROJECT="$PROJECT_DIR/Ricochey.uproject"
LOCK_HELPER="$PROJECT_DIR/Scripts/ricochey_unreal_lock.sh"

RES_LIST="${RICOCHEY_BENCH_RES:-1920x1080 2560x1440 3840x2160}"
SECONDS_WINDOW="${RICOCHEY_BENCH_SECONDS:-60}"
WARMUP="${RICOCHEY_BENCH_WARMUP:-8}"
STAGE="${RICOCHEY_BENCH_STAGE:-1}"
STATIC_MODE="${RICOCHEY_BENCH_STATIC:-0}"
GATE_RES_LIST="${RICOCHEY_BENCH_GATE_RES:-3840x2160}"
MIN_AVG_FPS="${RICOCHEY_BENCH_MIN_AVG_FPS:-60}"
MIN_LOW1_FPS="${RICOCHEY_BENCH_MIN_LOW1_FPS:-55}"
MAX_P99_MS="${RICOCHEY_BENCH_MAX_P99_MS:-18.2}"
MAX_DRIFT_PCT="${RICOCHEY_BENCH_MAX_DRIFT_PCT:-5.0}"
MAX_HITCH_PCT="${RICOCHEY_BENCH_MAX_HITCH_PCT:-0.1}"
MAX_VRAM_MIB="${RICOCHEY_BENCH_MAX_VRAM_MIB:-28672}"
MAX_REJECTED="${RICOCHEY_BENCH_MAX_REJECTED:-0}"
REQUIRE_GPU_TIMING="${RICOCHEY_BENCH_REQUIRE_GPU_TIMING:-1}"
REQUIRE_CLEAN_GIT="${RICOCHEY_BENCH_REQUIRE_CLEAN_GIT:-1}"
GPU_INDEX="${RICOCHEY_BENCH_GPU_INDEX:-0}"

for COMMAND in awk cp date git grep head hostname jq mkdir mv nvidia-smi sed timeout touch uname wc; do
  command -v "$COMMAND" >/dev/null 2>&1 || die "commande requise absente: $COMMAND"
done

[[ -x "$EDITOR" ]] || die "UnrealEditor introuvable: $EDITOR"
[[ -f "$UPROJECT" ]] || die "projet introuvable: $UPROJECT"
[[ -r "$LOCK_HELPER" ]] || die "helper de verrou introuvable: $LOCK_HELPER"

is_uint "$SECONDS_WINDOW" && (( SECONDS_WINDOW >= 10 && SECONDS_WINDOW <= 1800 )) ||
  die "RICOCHEY_BENCH_SECONDS doit etre un entier entre 10 et 1800"
is_uint "$WARMUP" && (( WARMUP <= 120 )) ||
  die "RICOCHEY_BENCH_WARMUP doit etre un entier entre 0 et 120"
is_uint "$STAGE" && (( STAGE >= 1 && STAGE <= 50 )) ||
  die "RICOCHEY_BENCH_STAGE doit etre un entier entre 1 et 50"
[[ "$STATIC_MODE" == "0" || "$STATIC_MODE" == "1" ]] ||
  die "RICOCHEY_BENCH_STATIC doit valoir 0 ou 1"
[[ "$REQUIRE_GPU_TIMING" == "0" || "$REQUIRE_GPU_TIMING" == "1" ]] ||
  die "RICOCHEY_BENCH_REQUIRE_GPU_TIMING doit valoir 0 ou 1"
[[ "$REQUIRE_CLEAN_GIT" == "0" || "$REQUIRE_CLEAN_GIT" == "1" ]] ||
  die "RICOCHEY_BENCH_REQUIRE_CLEAN_GIT doit valoir 0 ou 1"
is_uint "$GPU_INDEX" || die "RICOCHEY_BENCH_GPU_INDEX doit etre un entier positif"
is_uint "$MAX_REJECTED" || die "RICOCHEY_BENCH_MAX_REJECTED doit etre un entier positif"

for VALUE_NAME in MIN_AVG_FPS MIN_LOW1_FPS MAX_P99_MS MAX_DRIFT_PCT MAX_HITCH_PCT MAX_VRAM_MIB; do
  VALUE="${!VALUE_NAME}"
  is_number "$VALUE" && num_ge "$VALUE" 0 || die "seuil numerique invalide: $VALUE_NAME=$VALUE"
done

read -r -a RESOLUTIONS <<< "$RES_LIST"
read -r -a GATE_RESOLUTIONS <<< "$GATE_RES_LIST"
(( ${#RESOLUTIONS[@]} > 0 )) || die "aucune resolution demandee"
(( ${#GATE_RESOLUTIONS[@]} > 0 )) || die "aucune resolution de gate demandee"

declare -A REQUESTED_RES=()
for RES in "${RESOLUTIONS[@]}"; do
  [[ "$RES" =~ ^[1-9][0-9]*x[1-9][0-9]*$ ]] || die "resolution invalide: $RES"
  [[ -z "${REQUESTED_RES[$RES]:-}" ]] || die "resolution dupliquee: $RES"
  REQUESTED_RES[$RES]=1
done

declare -A GATED_RES=()
for RES in "${GATE_RESOLUTIONS[@]}"; do
  [[ "$RES" =~ ^[1-9][0-9]*x[1-9][0-9]*$ ]] || die "resolution de gate invalide: $RES"
  [[ -n "${REQUESTED_RES[$RES]:-}" ]] ||
    die "la resolution de gate $RES n'est pas dans RICOCHEY_BENCH_RES"
  [[ -z "${GATED_RES[$RES]:-}" ]] || die "resolution de gate dupliquee: $RES"
  GATED_RES[$RES]=1
done

STAMP="$(date -u +%Y%m%dT%H%M%SZ)"
LABEL="${RICOCHEY_BENCH_LABEL:-david-pc-bench-${STAMP}-$$}"
[[ "$LABEL" =~ ^[A-Za-z0-9][A-Za-z0-9._-]*$ ]] ||
  die "RICOCHEY_BENCH_LABEL contient des caracteres interdits"
OUTDIR="$REPO_DIR/out/qa/$LABEL"
[[ ! -e "$OUTDIR" ]] || die "sortie deja existante (refus de reutiliser des preuves): $OUTDIR"

# Le verrou est acquis apres le preflight statique et avant toute sortie ou
# action moteur. Le helper rend 75 sans lancer UE si un autre projet travaille.
source "$LOCK_HELPER" || exit $?

mkdir -p "$REPO_DIR/out/qa" || die "impossible de creer $REPO_DIR/out/qa"
mkdir "$OUTDIR" || die "impossible de creer la sortie unique: $OUTDIR"

BENCH_SAVED="$PROJECT_DIR/Saved/Bench"
REPORT_JSON="$OUTDIR/bench_report.json"
REPORT_JSON_PART="$OUTDIR/bench_report.json.partial"
REPORT_MD="$OUTDIR/bench_report.md"
METADATA_JSON="$OUTDIR/metadata.json"
METADATA_JSON_PART="$OUTDIR/metadata.json.partial"
RUNS_JSONL="$OUTDIR/bench_runs.jsonl"
: > "$RUNS_JSONL"

SMI_PID=""
cleanup_sampler() {
  if [[ -n "${SMI_PID:-}" ]]; then
    kill "$SMI_PID" 2>/dev/null || true
    wait "$SMI_PID" 2>/dev/null || true
    SMI_PID=""
  fi
}
cleanup_bench() {
  local status=$?
  trap - EXIT
  cleanup_sampler
  if declare -F ricochey_unreal_lock_release >/dev/null 2>&1; then
    ricochey_unreal_lock_release
  fi
  exit "$status"
}
trap cleanup_bench EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
trap 'exit 129' HUP

GIT_COMMIT="$(git -C "$REPO_DIR" rev-parse --verify HEAD 2>/dev/null)" ||
  die "$REPO_DIR n'est pas un depot Git valide"
GIT_BRANCH="$(git -C "$REPO_DIR" symbolic-ref --short -q HEAD 2>/dev/null || true)"
[[ -n "$GIT_BRANCH" ]] || GIT_BRANCH="DETACHED"
GIT_DESCRIBE="$(git -C "$REPO_DIR" describe --always --dirty --tags 2>/dev/null || true)"
GIT_DIRTY=false
[[ -z "$(git -C "$REPO_DIR" status --porcelain --untracked-files=normal 2>/dev/null)" ]] || GIT_DIRTY=true
if [[ "$REQUIRE_CLEAN_GIT" == "1" && "$GIT_DIRTY" == "true" ]]; then
  die "depot Git sale; benchmark de qualification refuse"
fi
HOST_NAME="$(hostname -f 2>/dev/null || hostname)"
KERNEL="$(uname -srmo)"
GPU_NAME="$(nvidia-smi --id="$GPU_INDEX" --query-gpu=name --format=csv,noheader,nounits 2>/dev/null | head -n1 | trim)"
GPU_UUID="$(nvidia-smi --id="$GPU_INDEX" --query-gpu=uuid --format=csv,noheader,nounits 2>/dev/null | head -n1 | trim)"
GPU_DRIVER="$(nvidia-smi --id="$GPU_INDEX" --query-gpu=driver_version --format=csv,noheader,nounits 2>/dev/null | head -n1 | trim)"
GPU_TOTAL_MIB="$(nvidia-smi --id="$GPU_INDEX" --query-gpu=memory.total --format=csv,noheader,nounits 2>/dev/null | head -n1 | trim)"
[[ -n "$GPU_NAME" && -n "$GPU_UUID" && -n "$GPU_DRIVER" ]] ||
  die "metadonnees nvidia-smi indisponibles pour le GPU $GPU_INDEX"
is_number "$GPU_TOTAL_MIB" || die "memoire GPU totale invalide: $GPU_TOTAL_MIB"

if ! jq -n \
  --arg stampUtc "$STAMP" \
  --arg host "$HOST_NAME" \
  --arg kernel "$KERNEL" \
  --arg gitCommit "$GIT_COMMIT" \
  --arg gitBranch "$GIT_BRANCH" \
  --arg gitDescribe "$GIT_DESCRIBE" \
  --arg gitDirty "$GIT_DIRTY" \
  --arg editor "$EDITOR" \
  --arg gpuIndex "$GPU_INDEX" \
  --arg gpuName "$GPU_NAME" \
  --arg gpuUuid "$GPU_UUID" \
  --arg gpuDriver "$GPU_DRIVER" \
  --arg gpuTotalMiB "$GPU_TOTAL_MIB" \
  '{
    stampUtc: $stampUtc,
    host: $host,
    kernel: $kernel,
    git: {
      commit: $gitCommit,
      branch: $gitBranch,
      describe: $gitDescribe,
      dirty: ($gitDirty == "true")
    },
    unrealEditor: $editor,
    gpu: {
      index: ($gpuIndex | tonumber),
      name: $gpuName,
      uuid: $gpuUuid,
      driver: $gpuDriver,
      totalMemoryMiB: ($gpuTotalMiB | tonumber)
    }
  }' > "$METADATA_JSON_PART"; then
  die "echec de generation des metadonnees JSON"
fi
jq -e . "$METADATA_JSON_PART" >/dev/null || die "metadata.json invalide"
mv "$METADATA_JSON_PART" "$METADATA_JSON" || die "publication metadata.json impossible"

echo "== Ricochey bench fail-closed =="
echo "  commit   : $GIT_COMMIT ($GIT_BRANCH, dirty=$GIT_DIRTY)"
echo "  machine  : $HOST_NAME / $KERNEL"
echo "  GPU      : $GPU_NAME / pilote $GPU_DRIVER / ${GPU_TOTAL_MIB} MiB"
echo "  moteur   : $ENGINE_ROOT"
echo "  sortie   : $OUTDIR"
echo "  res      : ${RESOLUTIONS[*]}"
echo "  gates    : ${GATE_RESOLUTIONS[*]}"
echo "  fenetre  : ${SECONDS_WINDOW}s (warmup ${WARMUP}s), stage $STAGE, static=$STATIC_MODE"
echo

printf '# Ricochey — rapport de performance (%s)\n\n' "$STAMP" > "$REPORT_MD"
printf -- '- Commit : `%s` (`%s`, dirty=%s)\n' "$GIT_COMMIT" "$GIT_BRANCH" "$GIT_DIRTY" >> "$REPORT_MD"
printf -- '- Hote : `%s` — `%s`\n' "$HOST_NAME" "$KERNEL" >> "$REPORT_MD"
printf -- '- GPU : `%s` — pilote `%s` — %s MiB\n' "$GPU_NAME" "$GPU_DRIVER" "$GPU_TOTAL_MIB" >> "$REPORT_MD"
printf -- '- Seuils %s : avg >= %s FPS ; 1%% low >= %s FPS ; p99 <= %s ms ; |derive| <= %s%% ; hitches < %s%% ; VRAM <= %s MiB\n\n' \
  "${GATE_RESOLUTIONS[*]}" "$MIN_AVG_FPS" "$MIN_LOW1_FPS" "$MAX_P99_MS" "$MAX_DRIFT_PCT" "$MAX_HITCH_PCT" "$MAX_VRAM_MIB" >> "$REPORT_MD"
printf '| Resolution | Statut | avg FPS | 1%% low | p99 ms | GPU ms | hitches %% | derive %% | VRAM max MiB | Raisons |\n' >> "$REPORT_MD"
printf '|---|---|---:|---:|---:|---:|---:|---:|---:|---|\n' >> "$REPORT_MD"

STATIC_ARGS=()
[[ "$STATIC_MODE" == "1" ]] && STATIC_ARGS+=("-RicocheyBenchStatic")

kv_line() {
  printf '%s\n' "$1" | grep -oE "(^| )$2=[^ ]+" | tail -n1 | cut -d= -f2
}

TOTAL_RUNS=0
FAILED_RUNS=0
GATED_RUNS=0
GATE_FAILURES=0

for RES in "${RESOLUTIONS[@]}"; do
  (( TOTAL_RUNS += 1 ))
  W="${RES%x*}"
  H="${RES#*x}"
  RUN_LOG="$OUTDIR/run_${RES}.log"
  VRAM_CSV="$OUTDIR/vram_${RES}.csv"
  RUN_MARKER="$OUTDIR/.run_${RES}.started"
  RUN_REASONS=()
  add_reason() {
    RUN_REASONS+=("$1")
  }

  ACTUAL_RES=""
  FRAMES=""
  MEASURED_SECONDS=""
  S0=""
  S1=""
  AVGFPS=""
  LOWFPS=""
  AVGMS=""
  P99=""
  GPUMS=""
  GAMEMS=""
  RENDERMS=""
  HITCH=""
  HITCH_PCT=""
  DRIFT=""
  ABS_DRIFT=""
  GPUVALID=""
  REJECTED=""
  VRAM_MAX=""
  VRAM_AVG=""
  ENGINE_JSON_OUT=""
  ENGINE_CSV_OUT=""
  SUMMARY_FIELDS_VALID=1
  ENGINE_JSON_VALID=0
  CSV_VALID=0
  IS_GATED=0
  [[ -n "${GATED_RES[$RES]:-}" ]] && IS_GATED=1
  (( IS_GATED == 0 )) || (( GATED_RUNS += 1 ))

  echo "-- $RES --"
  touch "$RUN_MARKER" || add_reason "creation_marqueur_fraicheur_impossible"

  printf 'memory_used_mib,gpu_util_pct\n' > "$VRAM_CSV"
  nvidia-smi --id="$GPU_INDEX" \
    --query-gpu=memory.used,utilization.gpu \
    --format=csv,noheader,nounits -lms 250 >> "$VRAM_CSV" 2>/dev/null &
  SMI_PID=$!

  RUN_TIMEOUT=$(( SECONDS_WINDOW + WARMUP + 360 ))
  timeout --signal=TERM --kill-after=30s "${RUN_TIMEOUT}s" \
    "$EDITOR" "$UPROJECT" \
    -game -vulkan -RicocheyUltra -RenderOffscreen -ForceRes -ResX="$W" -ResY="$H" \
    -RicocheyBench "${STATIC_ARGS[@]}" -RicocheyBenchStage="$STAGE" \
    -RicocheyBenchSeconds="$SECONDS_WINDOW" -RicocheyBenchWarmup="$WARMUP" \
    -unattended -nosplash -nopause \
    > "$RUN_LOG" 2>&1
  RC=$?
  cleanup_sampler

  (( RC == 0 )) || add_reason "code_sortie_moteur=$RC"
  if grep -Fq 'RICOCHEY_BENCH_ERROR' "$RUN_LOG"; then
    add_reason "RICOCHEY_BENCH_ERROR_present"
  fi
  ULTRA_OK_COUNT="$(grep -Fc 'RICOCHEY_ULTRA_PROFILE_STATUS status=OK' "$RUN_LOG" || true)"
  (( ULTRA_OK_COUNT >= 1 )) || add_reason "profil_ultra_readback_OK_absent"
  if grep -Fq 'RICOCHEY_ULTRA_PROFILE_STATUS status=ERROR' "$RUN_LOG"; then
    add_reason "profil_ultra_readback_ERROR_present"
  fi
  SUMMARY_COUNT="$(grep -Fc 'RICOCHEY_BENCH_SUMMARY res=' "$RUN_LOG" || true)"
  [[ "$SUMMARY_COUNT" == "1" ]] || add_reason "nombre_resumes=${SUMMARY_COUNT}_attendu=1"

  if [[ "$SUMMARY_COUNT" == "1" ]]; then
    SUMMARY_LINE="$(grep -F 'RICOCHEY_BENCH_SUMMARY res=' "$RUN_LOG" | tail -n1)"
    ACTUAL_RES="$(kv_line "$SUMMARY_LINE" res)"
    FRAMES="$(kv_line "$SUMMARY_LINE" frames)"
    MEASURED_SECONDS="$(kv_line "$SUMMARY_LINE" seconds)"
    S0="$(kv_line "$SUMMARY_LINE" stageStart)"
    S1="$(kv_line "$SUMMARY_LINE" stageEnd)"
    AVGFPS="$(kv_line "$SUMMARY_LINE" avgFps)"
    LOWFPS="$(kv_line "$SUMMARY_LINE" low1pctFps)"
    AVGMS="$(kv_line "$SUMMARY_LINE" avgMs)"
    P99="$(kv_line "$SUMMARY_LINE" p99Ms)"
    GPUMS="$(kv_line "$SUMMARY_LINE" gpuMs)"
    GAMEMS="$(kv_line "$SUMMARY_LINE" gameMs)"
    RENDERMS="$(kv_line "$SUMMARY_LINE" renderMs)"
    HITCH="$(kv_line "$SUMMARY_LINE" hitches)"
    DRIFT="$(kv_line "$SUMMARY_LINE" driftPct)"
    GPUVALID="$(kv_line "$SUMMARY_LINE" gpuTimingValid)"
    REJECTED="$(kv_line "$SUMMARY_LINE" rejected)"

    [[ "$ACTUAL_RES" =~ ^[1-9][0-9]*x[1-9][0-9]*$ ]] || {
      add_reason "champ_res_invalide=${ACTUAL_RES:-absent}"
      SUMMARY_FIELDS_VALID=0
    }
    for FIELD_NAME in FRAMES S0 S1 HITCH GPUVALID REJECTED; do
      FIELD_VALUE="${!FIELD_NAME}"
      is_uint "$FIELD_VALUE" || {
        add_reason "champ_${FIELD_NAME}_invalide=${FIELD_VALUE:-absent}"
        SUMMARY_FIELDS_VALID=0
      }
    done
    for FIELD_NAME in MEASURED_SECONDS AVGFPS LOWFPS AVGMS P99 GPUMS GAMEMS RENDERMS DRIFT; do
      FIELD_VALUE="${!FIELD_NAME}"
      is_number "$FIELD_VALUE" || {
        add_reason "champ_${FIELD_NAME}_invalide=${FIELD_VALUE:-absent}"
        SUMMARY_FIELDS_VALID=0
      }
    done

    if (( SUMMARY_FIELDS_VALID == 1 )); then
      [[ "$ACTUAL_RES" == "$RES" ]] || add_reason "resolution_rendue=${ACTUAL_RES}_attendue=$RES"
      (( FRAMES > 1 )) || add_reason "frames_insuffisantes=$FRAMES"
      (( S0 == STAGE )) || add_reason "stage_depart=${S0}_attendu=$STAGE"
      if [[ "$STATIC_MODE" == "1" ]] && (( S1 != STAGE )); then
        add_reason "stage_static_a_derive=$S0->$S1"
      fi
      num_ge "$MEASURED_SECONDS" "$SECONDS_WINDOW" ||
        add_reason "fenetre_mesuree=${MEASURED_SECONDS}s_attendue>=${SECONDS_WINDOW}s"
      [[ "$GPUVALID" == "0" || "$GPUVALID" == "1" ]] ||
        add_reason "gpuTimingValid_hors_domaine=$GPUVALID"
      if [[ "$REQUIRE_GPU_TIMING" == "1" && "$GPUVALID" != "1" ]]; then
        add_reason "gpu_timing_invalide"
      fi
      (( REJECTED <= MAX_REJECTED )) ||
        add_reason "frames_rejetees=${REJECTED}_max=$MAX_REJECTED"

      ENGINE_STEM="bench_${ACTUAL_RES}_stage${S0}"
      ENGINE_JSON_SRC="$BENCH_SAVED/${ENGINE_STEM}.json"
      ENGINE_CSV_SRC="$BENCH_SAVED/${ENGINE_STEM}.csv"
      ENGINE_JSON_CANDIDATE="$OUTDIR/engine_${RES}_stage${S0}.json"
      ENGINE_CSV_CANDIDATE="$OUTDIR/engine_${RES}_stage${S0}.csv"

      if [[ ! -s "$ENGINE_JSON_SRC" || ! "$ENGINE_JSON_SRC" -nt "$RUN_MARKER" ]]; then
        add_reason "rapport_moteur_json_absent_ou_non_frais"
      else
        if jq -e \
          --arg res "$ACTUAL_RES" \
          --argjson frames "$FRAMES" \
          --argjson stageStart "$S0" \
          --argjson stageEnd "$S1" \
          --argjson gpuValid "$GPUVALID" \
          --argjson rejected "$REJECTED" \
          '
            type == "object" and
            .resolution == $res and
            .frames == $frames and
            .stageStart == $stageStart and
            .stageEnd == $stageEnd and
            .gpuTimingValid == ($gpuValid == 1) and
            .rejectedFrames == $rejected and
            (.seconds | type == "number") and .seconds > 0 and
            (.avgFps | type == "number") and .avgFps > 0 and
            (.low1pctFps | type == "number") and .low1pctFps >= 0 and
            (.frameMs.avg | type == "number") and .frameMs.avg > 0 and
            (.frameMs.p99 | type == "number") and .frameMs.p99 > 0 and
            (.gameThreadMs | type == "number") and .gameThreadMs >= 0 and
            (.renderThreadMs | type == "number") and .renderThreadMs >= 0 and
            (.gpuMs.avg | type == "number") and
            (.hitches | type == "number") and .hitches >= 0 and
            (.driftPct | type == "number")
          ' "$ENGINE_JSON_SRC" >/dev/null; then
          ENGINE_JSON_VALID=1
          AVGFPS="$(jq -r '.avgFps' "$ENGINE_JSON_SRC")"
          LOWFPS="$(jq -r '.low1pctFps' "$ENGINE_JSON_SRC")"
          AVGMS="$(jq -r '.frameMs.avg' "$ENGINE_JSON_SRC")"
          P99="$(jq -r '.frameMs.p99' "$ENGINE_JSON_SRC")"
          GPUMS="$(jq -r '.gpuMs.avg' "$ENGINE_JSON_SRC")"
          GAMEMS="$(jq -r '.gameThreadMs' "$ENGINE_JSON_SRC")"
          RENDERMS="$(jq -r '.renderThreadMs' "$ENGINE_JSON_SRC")"
          HITCH="$(jq -r '.hitches' "$ENGINE_JSON_SRC")"
          DRIFT="$(jq -r '.driftPct' "$ENGINE_JSON_SRC")"
        else
          add_reason "rapport_moteur_json_invalide_ou_incoherent"
        fi
        if cp "$ENGINE_JSON_SRC" "$ENGINE_JSON_CANDIDATE"; then
          ENGINE_JSON_OUT="$ENGINE_JSON_CANDIDATE"
        else
          add_reason "copie_rapport_moteur_json_impossible"
        fi
      fi

      if [[ ! -s "$ENGINE_CSV_SRC" || ! "$ENGINE_CSV_SRC" -nt "$RUN_MARKER" ]]; then
        add_reason "rapport_moteur_csv_absent_ou_non_frais"
      else
        if awk -F, '
          function number(v) { return v ~ /^-?[0-9]+([.][0-9]+)?$/ }
          NR == 1 {
            if ($0 != "frame,frameMs,gameMs,renderMs,gpuMs") bad = 1
            next
          }
          {
            if (NF != 5 || $1 != NR - 2 || !number($2) || !number($3) || !number($4) || !number($5)) bad = 1
            rows++
          }
          END { exit (bad || rows != expected) ? 1 : 0 }
        ' expected="$FRAMES" "$ENGINE_CSV_SRC"; then
          CSV_VALID=1
        else
          add_reason "rapport_moteur_csv_invalide_ou_nombre_lignes_incoherent"
        fi
        if cp "$ENGINE_CSV_SRC" "$ENGINE_CSV_CANDIDATE"; then
          ENGINE_CSV_OUT="$ENGINE_CSV_CANDIDATE"
        else
          add_reason "copie_rapport_moteur_csv_impossible"
        fi
      fi
    fi
  fi

  if [[ -s "$VRAM_CSV" ]]; then
    read -r VRAM_MAX VRAM_AVG < <(
      awk -F, '
        NR > 1 && $1 ~ /^[[:space:]]*[0-9]+([.][0-9]+)?[[:space:]]*$/ {
          value = $1 + 0
          count++
          sum += value
          if (value > max) max = value
        }
        END {
          if (count > 0) printf "%.0f %.0f\n", max, sum / count
        }
      ' "$VRAM_CSV"
    ) || true
  fi
  if ! is_number "$VRAM_MAX" || ! is_number "$VRAM_AVG"; then
    add_reason "echantillonnage_vram_absent_ou_invalide"
  fi

  if (( ENGINE_JSON_VALID == 1 )); then
    HITCH_PCT="$(awk -v h="$HITCH" -v f="$FRAMES" 'BEGIN { printf "%.6f", f > 0 ? (100.0 * h / f) : 100.0 }')"
    ABS_DRIFT="$(awk -v d="$DRIFT" 'BEGIN { if (d < 0) d = -d; printf "%.6f", d }')"
  fi

  if (( IS_GATED == 1 )); then
    if (( ENGINE_JSON_VALID == 0 )); then
      add_reason "gates_non_evaluables_sans_json_moteur_valide"
    else
      num_ge "$AVGFPS" "$MIN_AVG_FPS" || add_reason "avgFps=${AVGFPS}_min=$MIN_AVG_FPS"
      num_ge "$LOWFPS" "$MIN_LOW1_FPS" || add_reason "low1pctFps=${LOWFPS}_min=$MIN_LOW1_FPS"
      num_le "$P99" "$MAX_P99_MS" || add_reason "p99Ms=${P99}_max=$MAX_P99_MS"
      num_le "$ABS_DRIFT" "$MAX_DRIFT_PCT" || add_reason "absDriftPct=${ABS_DRIFT}_max=$MAX_DRIFT_PCT"
      num_lt "$HITCH_PCT" "$MAX_HITCH_PCT" || add_reason "hitchPct=${HITCH_PCT}_doit_etre_inferieur_a=$MAX_HITCH_PCT"
      if is_number "$VRAM_MAX"; then
        num_le "$VRAM_MAX" "$MAX_VRAM_MIB" || add_reason "vramMaxMiB=${VRAM_MAX}_max=$MAX_VRAM_MIB"
      fi
    fi
  fi

  if (( ${#RUN_REASONS[@]} == 0 )); then
    RUN_STATUS="passed"
    REASON_TEXT="OK"
    echo "   OK frames=$FRAMES avgFps=$AVGFPS 1%low=$LOWFPS p99=${P99}ms gpu=${GPUMS}ms vramMax=${VRAM_MAX}MiB"
  else
    RUN_STATUS="failed"
    (( FAILED_RUNS += 1 ))
    (( IS_GATED == 0 )) || (( GATE_FAILURES += 1 ))
    REASON_TEXT="$(IFS='; '; echo "${RUN_REASONS[*]}")"
    echo "   ECHEC: $REASON_TEXT"
  fi

  if (( ${#RUN_REASONS[@]} > 0 )); then
    REASONS_JSON="$(printf '%s\n' "${RUN_REASONS[@]}" | jq -Rsc 'split("\n")[:-1]')"
  else
    REASONS_JSON='[]'
  fi

  if ! jq -cn \
    --arg requestedResolution "$RES" \
    --arg actualResolution "$ACTUAL_RES" \
    --arg status "$RUN_STATUS" \
    --arg isGated "$IS_GATED" \
    --arg exitCode "$RC" \
    --arg frames "$FRAMES" \
    --arg seconds "$MEASURED_SECONDS" \
    --arg stageStart "$S0" \
    --arg stageEnd "$S1" \
    --arg avgFps "$AVGFPS" \
    --arg low1pctFps "$LOWFPS" \
    --arg avgMs "$AVGMS" \
    --arg p99Ms "$P99" \
    --arg gpuMs "$GPUMS" \
    --arg gpuTimingValid "$GPUVALID" \
    --arg gameThreadMs "$GAMEMS" \
    --arg renderThreadMs "$RENDERMS" \
    --arg hitches "$HITCH" \
    --arg hitchPct "$HITCH_PCT" \
    --arg rejectedFrames "$REJECTED" \
    --arg driftPct "$DRIFT" \
    --arg absDriftPct "$ABS_DRIFT" \
    --arg vramCardMaxMiB "$VRAM_MAX" \
    --arg vramCardAvgRunMiB "$VRAM_AVG" \
    --arg engineJson "$ENGINE_JSON_OUT" \
    --arg engineCsv "$ENGINE_CSV_OUT" \
    --argjson reasons "$REASONS_JSON" \
    '
      def number_or_null: tonumber?;
      {
        requestedResolution: $requestedResolution,
        actualResolution: (if $actualResolution == "" then null else $actualResolution end),
        status: $status,
        gated: ($isGated == "1"),
        reasons: $reasons,
        engineExitCode: ($exitCode | tonumber),
        frames: ($frames | number_or_null),
        measuredSeconds: ($seconds | number_or_null),
        stageStart: ($stageStart | number_or_null),
        stageEnd: ($stageEnd | number_or_null),
        avgFps: ($avgFps | number_or_null),
        low1pctFps: ($low1pctFps | number_or_null),
        avgMs: ($avgMs | number_or_null),
        p99Ms: ($p99Ms | number_or_null),
        gpuMs: ($gpuMs | number_or_null),
        gpuTimingValid: (if $gpuTimingValid == "1" then true elif $gpuTimingValid == "0" then false else null end),
        gameThreadMs: ($gameThreadMs | number_or_null),
        renderThreadMs: ($renderThreadMs | number_or_null),
        hitches: ($hitches | number_or_null),
        hitchPct: ($hitchPct | number_or_null),
        rejectedFrames: ($rejectedFrames | number_or_null),
        driftPct: ($driftPct | number_or_null),
        absDriftPct: ($absDriftPct | number_or_null),
        vramCardMaxMiB: ($vramCardMaxMiB | number_or_null),
        vramCardAvgRunMiB: ($vramCardAvgRunMiB | number_or_null),
        engineJson: (if $engineJson == "" then null else $engineJson end),
        engineCsv: (if $engineCsv == "" then null else $engineCsv end)
      }
    ' >> "$RUNS_JSONL"; then
    die "impossible d'enregistrer le resultat JSON du run $RES"
  fi

  printf '| %s | %s | %s | %s | %s | %s | %s | %s | %s | %s |\n' \
    "$RES" "$RUN_STATUS" "${AVGFPS:--}" "${LOWFPS:--}" "${P99:--}" "${GPUMS:--}" \
    "${HITCH_PCT:--}" "${DRIFT:--}" "${VRAM_MAX:--}" "$REASON_TEXT" >> "$REPORT_MD"
done

OVERALL_PASSED=false
(( FAILED_RUNS == 0 && GATED_RUNS == ${#GATE_RESOLUTIONS[@]} && GATE_FAILURES == 0 )) && OVERALL_PASSED=true

if ! jq -n \
  --slurpfile metadata "$METADATA_JSON" \
  --slurpfile runs "$RUNS_JSONL" \
  --arg label "$LABEL" \
  --arg windowSeconds "$SECONDS_WINDOW" \
  --arg warmupSeconds "$WARMUP" \
  --arg stage "$STAGE" \
  --arg staticMode "$STATIC_MODE" \
  --arg gateResolutions "$GATE_RES_LIST" \
  --arg minAvgFps "$MIN_AVG_FPS" \
  --arg minLow1Fps "$MIN_LOW1_FPS" \
  --arg maxP99Ms "$MAX_P99_MS" \
  --arg maxDriftPct "$MAX_DRIFT_PCT" \
  --arg maxHitchPct "$MAX_HITCH_PCT" \
  --arg maxVramMiB "$MAX_VRAM_MIB" \
  --arg maxRejected "$MAX_REJECTED" \
  --arg requireGpuTiming "$REQUIRE_GPU_TIMING" \
  --arg totalRuns "$TOTAL_RUNS" \
  --arg failedRuns "$FAILED_RUNS" \
  --arg gatedRuns "$GATED_RUNS" \
  --arg gateFailures "$GATE_FAILURES" \
  --arg passed "$OVERALL_PASSED" \
  '{
    schemaVersion: 2,
    label: $label,
    metadata: $metadata[0],
    settings: {
      windowSeconds: ($windowSeconds | tonumber),
      warmupSeconds: ($warmupSeconds | tonumber),
      stage: ($stage | tonumber),
      static: ($staticMode == "1")
    },
    thresholds: {
      gateResolutions: ($gateResolutions | split(" ") | map(select(length > 0))),
      minAvgFps: ($minAvgFps | tonumber),
      minLow1pctFps: ($minLow1Fps | tonumber),
      maxP99Ms: ($maxP99Ms | tonumber),
      maxAbsDriftPct: ($maxDriftPct | tonumber),
      maxHitchPctExclusive: ($maxHitchPct | tonumber),
      maxVramMiB: ($maxVramMiB | tonumber),
      maxRejectedFrames: ($maxRejected | tonumber),
      requireGpuTiming: ($requireGpuTiming == "1")
    },
    summary: {
      totalRuns: ($totalRuns | tonumber),
      failedRuns: ($failedRuns | tonumber),
      gatedRuns: ($gatedRuns | tonumber),
      gateFailures: ($gateFailures | tonumber),
      passed: ($passed == "true")
    },
    runs: $runs
  }' > "$REPORT_JSON_PART"; then
  die "echec de generation du rapport JSON final"
fi

jq -e \
  --argjson expectedRuns "$TOTAL_RUNS" \
  '.schemaVersion == 2 and (.runs | length) == $expectedRuns and (.summary.passed | type == "boolean")' \
  "$REPORT_JSON_PART" >/dev/null || die "rapport JSON final invalide ou incomplet"
mv "$REPORT_JSON_PART" "$REPORT_JSON" || die "publication du rapport JSON impossible"

if [[ "$OVERALL_PASSED" == "true" ]]; then
  printf '\n**VERDICT : PASS** — %d/%d runs valides, toutes les gates respectees.\n' "$TOTAL_RUNS" "$TOTAL_RUNS" >> "$REPORT_MD"
  FINAL_RC=0
else
  printf '\n**VERDICT : FAIL** — %d/%d runs en echec, %d echec(s) sur les resolutions gatees.\n' "$FAILED_RUNS" "$TOTAL_RUNS" "$GATE_FAILURES" >> "$REPORT_MD"
  FINAL_RC=1
fi

echo
echo "== Rapport =="
cat "$REPORT_MD"
echo
echo "Ecrit : $REPORT_MD"
echo "        $REPORT_JSON"
echo "        $METADATA_JSON"
echo "Verdict : $OVERALL_PASSED (exit $FINAL_RC)"
exit "$FINAL_RC"
