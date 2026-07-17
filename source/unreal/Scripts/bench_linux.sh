#!/usr/bin/env bash
# Harnais de performance reproductible pour Ricochey (Linux / RTX 5090).
#
# Lance le jeu reel (-RicocheyBench : pilote honnete + god mode, vrai RHI
# Vulkan, rendu OFFSCREEN pour ne jamais toucher l'ecran :1 de David) a
# plusieurs resolutions, echantillonne en parallele la VRAM via nvidia-smi,
# recolte la ligne RICOCHEY_BENCH_SUMMARY et produit un rapport agrege.
#
# Sorties : out/qa/<label>/  (logs par resolution, JSON/CSV moteur, VRAM
# nvidia-smi, bench_report.md et bench_report.json).
#
# Reglages (env) :
#   RICOCHEY_BENCH_RES        liste "LxH ..."   (def. "1920x1080 2560x1440 3840x2160")
#   RICOCHEY_BENCH_SECONDS    fenetre de mesure (def. 60)
#   RICOCHEY_BENCH_WARMUP     warmup exclu      (def. 8)
#   RICOCHEY_BENCH_STAGE      stage de depart   (def. 1)
#   RICOCHEY_BENCH_LABEL      dossier de sortie (def. david-pc-bench-<date UTC>)
#   UNREAL_ENGINE_ROOT        racine UE 5.8
#
# NB : pas de `set -e` — un echec sur UNE resolution (crash 4K, parse VRAM)
# ne doit jamais avorter les autres. Les preconditions critiques sont gardees
# explicitement plus bas.
set -uo pipefail

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
REPO_DIR="$(cd "$PROJECT_DIR/../.." && pwd)"
ENGINE_ROOT="${UNREAL_ENGINE_ROOT:-$HOME/Applications/UnrealEngine-5.8/UE_5.8}"
EDITOR="$ENGINE_ROOT/Engine/Binaries/Linux/UnrealEditor"
UPROJECT="$PROJECT_DIR/Ricochey.uproject"

RES_LIST="${RICOCHEY_BENCH_RES:-1920x1080 2560x1440 3840x2160}"
SECONDS_WINDOW="${RICOCHEY_BENCH_SECONDS:-60}"
WARMUP="${RICOCHEY_BENCH_WARMUP:-8}"
STAGE="${RICOCHEY_BENCH_STAGE:-1}"
# RICOCHEY_BENCH_STATIC=1 : bench en regime permanent sur UN stage (le pilote
# rallie sans avancer) -> queue de latence stable, sans hitch de transition.
STATIC_FLAG=""
[[ "${RICOCHEY_BENCH_STATIC:-0}" == "1" ]] && STATIC_FLAG="-RicocheyBenchStatic"
STAMP="$(date -u +%Y%m%d-%H%M%S)"
LABEL="${RICOCHEY_BENCH_LABEL:-david-pc-bench-$STAMP}"
OUTDIR="$REPO_DIR/out/qa/$LABEL"

if [[ ! -x "$EDITOR" ]]; then
  echo "UnrealEditor introuvable: $EDITOR" >&2
  exit 1
fi
if [[ ! -f "$UPROJECT" ]]; then
  echo "Projet introuvable: $UPROJECT" >&2
  exit 1
fi

mkdir -p "$OUTDIR"
BENCH_SAVED="$PROJECT_DIR/Saved/Bench"
REPORT_JSON="$OUTDIR/bench_report.json"
REPORT_MD="$OUTDIR/bench_report.md"

HAVE_SMI=0
if command -v nvidia-smi >/dev/null 2>&1; then HAVE_SMI=1; fi

echo "== Ricochey bench =="
echo "  moteur   : $ENGINE_ROOT"
echo "  sortie   : $OUTDIR"
echo "  res      : $RES_LIST"
echo "  fenetre  : ${SECONDS_WINDOW}s (warmup ${WARMUP}s), stage $STAGE"
echo "  nvidia-smi : $([[ $HAVE_SMI == 1 ]] && echo oui || echo NON)"
echo

printf '# Ricochey — rapport de performance (%s)\n\n' "$STAMP" > "$REPORT_MD"
printf '_RTX 5090 / UE 5.8 Vulkan, rendu offscreen, pilote honnete + god mode, warmup %ss exclu._\n\n' "$WARMUP" >> "$REPORT_MD"
printf '| Résolution | avg FPS | 1%% low FPS | avg ms | p99 ms | GPU ms | jeu ms | rendu ms | hitches | dérive %% | VRAM carte max (MiB) |\n' >> "$REPORT_MD"
printf '|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|\n' >> "$REPORT_MD"

echo '{'                                   >  "$REPORT_JSON"
printf '  "stamp": "%s",\n' "$STAMP"       >> "$REPORT_JSON"
printf '  "window_seconds": %s,\n' "$SECONDS_WINDOW" >> "$REPORT_JSON"
printf '  "warmup_seconds": %s,\n' "$WARMUP"          >> "$REPORT_JSON"
printf '  "stage": %s,\n' "$STAGE"         >> "$REPORT_JSON"
printf '  "runs": [\n'                     >> "$REPORT_JSON"

# Extrait "clef" d'une ligne RICOCHEY_BENCH_SUMMARY (format clef=valeur).
kv() { sed -n 's/.*RICOCHEY_BENCH_SUMMARY .*/&/p' "$1" | tail -n1 | grep -oE "$2=[^ ]+" | tail -n1 | cut -d= -f2; }

FIRST=1
for RES in $RES_LIST; do
  W="${RES%x*}"; H="${RES#*x}"
  RUN_LOG="$OUTDIR/run_${RES}.log"
  VRAM_CSV="$OUTDIR/vram_${RES}.csv"
  echo "-- $RES --"

  # Echantillonnage VRAM/GPU en parallele (250 ms) tant que le run tourne.
  # PAS de sous-shell : $! doit pointer nvidia-smi lui-meme, sinon kill ne tue
  # que le sous-shell et laisse nvidia-smi orphelin (sampling infini).
  SMI_PID=""
  if [[ $HAVE_SMI == 1 ]]; then
    printf 'memory_used_mib,gpu_util_pct\n' > "$VRAM_CSV"
    nvidia-smi --query-gpu=memory.used,utilization.gpu --format=csv,noheader,nounits -lms 250 >> "$VRAM_CSV" 2>/dev/null &
    SMI_PID=$!
  fi

  # Rendu OFFSCREEN : aucune fenetre visible -> :1 de David intact.
  # -ForceRes impose ResX/ResY (sinon le facteur DPI/desktop rabote la cible,
  # ex. 1920x1080 rendu a 888x500). La resolution reelle est verifiee dans le
  # resume : le rapport n'affiche jamais une resolution non atteinte.
  RUN_TIMEOUT=$(( SECONDS_WINDOW + WARMUP + 360 ))
  timeout "${RUN_TIMEOUT}s" "$EDITOR" "$UPROJECT" \
    -game -vulkan -RicocheyUltra -RenderOffscreen -ForceRes -ResX="$W" -ResY="$H" \
    -RicocheyBench $STATIC_FLAG -RicocheyBenchStage="$STAGE" \
    -RicocheyBenchSeconds="$SECONDS_WINDOW" -RicocheyBenchWarmup="$WARMUP" \
    -unattended -nosplash -nopause \
    > "$RUN_LOG" 2>&1
  RC=$?

  if [[ -n "$SMI_PID" ]]; then kill "$SMI_PID" 2>/dev/null || true; wait "$SMI_PID" 2>/dev/null || true; fi

  # On exige une ligne de resume SAINE (res=...). Un run degenere emet
  # RICOCHEY_BENCH_ERROR (jeton distinct) : il ne peut plus passer pour un run OK.
  if grep -q 'RICOCHEY_BENCH_ERROR' "$RUN_LOG" || ! grep -q 'RICOCHEY_BENCH_SUMMARY res=' "$RUN_LOG"; then
    echo "   ECHEC ($RES) rc=$RC — pas de resume valide (voir $RUN_LOG)"
    printf '| %s | — | — | — | — | — | — | — | — | — | ÉCHEC |\n' "$RES" >> "$REPORT_MD"
    continue
  fi

  # Resolution REELLEMENT rendue (le moteur logue GetSizeXY) : on l'affiche a la
  # place de la resolution demandee, et on signale tout ecart (clamp DPI/desktop).
  ACTUAL_RES=$(kv "$RUN_LOG" res)
  RES_LABEL="${ACTUAL_RES:-$RES}"
  if [[ -n "$ACTUAL_RES" && "$ACTUAL_RES" != "$RES" ]]; then
    echo "   RES-MISMATCH demande=$RES rendu=$ACTUAL_RES — la ligne porte la resolution RENDUE"
    RES_LABEL="$ACTUAL_RES ⚠"
  fi

  AVGFPS=$(kv "$RUN_LOG" avgFps);   LOWFPS=$(kv "$RUN_LOG" low1pctFps)
  AVGMS=$(kv "$RUN_LOG" avgMs);     P99=$(kv "$RUN_LOG" p99Ms)
  GPUMS=$(kv "$RUN_LOG" gpuMs);     GAMEMS=$(kv "$RUN_LOG" gameMs)
  RENDERMS=$(kv "$RUN_LOG" renderMs); HITCH=$(kv "$RUN_LOG" hitches)
  DRIFT=$(kv "$RUN_LOG" driftPct);  FRAMES=$(kv "$RUN_LOG" frames)
  S0=$(kv "$RUN_LOG" stageStart);   S1=$(kv "$RUN_LOG" stageEnd)
  GPUVALID=$(kv "$RUN_LOG" gpuTimingValid); REJECTED=$(kv "$RUN_LOG" rejected)

  # VRAM carte via nvidia-smi (memory.used = TOUTE la carte, pas ce process).
  # MAX = pic (fiable, = etat regime). La MOYENNE couvre boot+warmup+fenetre
  # (l'echantillonnage demarre avant l'editeur) : c'est une moyenne RUN, pas
  # fenetre — a lire comme indicatif. Le chiffre VRAM jeu (texture) est dans le
  # JSON moteur bench_*.json.
  VRAM_MAX="-"; VRAM_AVG="-"
  if [[ -f "$VRAM_CSV" ]]; then
    read -r VRAM_MAX VRAM_AVG < <(awk -F, 'NR>1 && $1+0>0 {n++; s+=$1; if($1>m)m=$1} END{if(n)printf "%d %d\n", m, s/n; else printf "- -\n"}' "$VRAM_CSV") || true
    [[ -z "${VRAM_MAX:-}" ]] && VRAM_MAX="-"
    [[ -z "${VRAM_AVG:-}" ]] && VRAM_AVG="-"
  fi

  # Marqueurs qualite (affichage MD uniquement ; le JSON garde les nombres bruts).
  GPU_CELL="$GPUMS"; [[ "${GPUVALID:-1}" == "0" ]] && GPU_CELL="n/a"
  HITCH_CELL="$HITCH"; [[ -n "${REJECTED:-}" && "${REJECTED:-0}" != "0" ]] && HITCH_CELL="$HITCH (+$REJECTED rej)"

  printf '| %s | %s | %s | %s | %s | %s | %s | %s | %s | %s | %s (moy run %s) |\n' \
    "$RES_LABEL" "$AVGFPS" "$LOWFPS" "$AVGMS" "$P99" "$GPU_CELL" "$GAMEMS" "$RENDERMS" "$HITCH_CELL" "$DRIFT" "$VRAM_MAX" "$VRAM_AVG" >> "$REPORT_MD"

  [[ $FIRST == 0 ]] && printf ',\n' >> "$REPORT_JSON"
  FIRST=0
  printf '    { "resolution": "%s", "requestedResolution": "%s", "frames": %s, "stageStart": %s, "stageEnd": %s, "avgFps": %s, "low1pctFps": %s, "avgMs": %s, "p99Ms": %s, "gpuMs": %s, "gpuTimingValid": %s, "gameThreadMs": %s, "renderThreadMs": %s, "hitches": %s, "rejectedFrames": %s, "driftPct": %s, "vramCardMaxMiB": "%s", "vramCardAvgRunMiB": "%s" }' \
    "${ACTUAL_RES:-$RES}" "$RES" "${FRAMES:-0}" "${S0:-0}" "${S1:-0}" "${AVGFPS:-0}" "${LOWFPS:-0}" "${AVGMS:-0}" "${P99:-0}" "${GPUMS:-0}" "${GPUVALID:-1}" "${GAMEMS:-0}" "${RENDERMS:-0}" "${HITCH:-0}" "${REJECTED:-0}" "${DRIFT:-0}" "$VRAM_MAX" "$VRAM_AVG" >> "$REPORT_JSON"

  # Rapport moteur durable (JSON + CSV brut par resolution).
  if [[ -d "$BENCH_SAVED" ]]; then
    cp -f "$BENCH_SAVED"/bench_"${W}x${H}"_stage*.json "$OUTDIR"/ 2>/dev/null || true
    cp -f "$BENCH_SAVED"/bench_"${W}x${H}"_stage*.csv  "$OUTDIR"/ 2>/dev/null || true
  fi

  echo "   OK  frames=$FRAMES  avgFps=$AVGFPS  1%low=$LOWFPS  gpu=${GPUMS}ms  vramMax=${VRAM_MAX}MiB  (stages $S0->$S1)"
done

printf '\n  ]\n}\n' >> "$REPORT_JSON"

echo
echo "== Rapport =="
cat "$REPORT_MD"
echo
echo "Ecrit : $REPORT_MD"
echo "        $REPORT_JSON"
echo "        (+ bench_*.json / bench_*.csv moteur et vram_*.csv dans $OUTDIR)"
