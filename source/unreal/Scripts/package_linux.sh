#!/usr/bin/env bash
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1

die()
{
  echo "ERREUR: $*" >&2
  exit 1
}

require_tool()
{
  command -v "$1" >/dev/null 2>&1 || die "outil requis introuvable: $1"
}

skip_enabled()
{
  local name="$1"
  local value="${!name-0}"
  [[ "$value" == "1" ]]
}

assert_repo_clean()
{
  local phase="$1"
  local status
  status="$(git -C "$REPO_DIR" status --porcelain=v1 --untracked-files=all)"
  if [[ -n "$status" ]]; then
    echo "Depot sale $phase; un master release doit provenir exactement d'un commit:" >&2
    printf '%s\n' "$status" | sed -n '1,80p' >&2
    exit 1
  fi
}

reset_generated_directory()
{
  local generated_dir="$1"
  case "$generated_dir" in
    "$PROJECT_DIR/Saved/Cooked/Linux"|"$PROJECT_DIR/Saved/StagedBuilds/Linux"|"$PROJECT_DIR/Intermediate/Staging")
      ;;
    *)
      die "refus de nettoyer un chemin hors liste blanche: $generated_dir"
      ;;
  esac
  [[ ! -L "$generated_dir" ]] || die "refus de nettoyer un lien symbolique genere: $generated_dir"
  rm -rf -- "$generated_dir"
}

write_sha256_manifest()
{
  local root="$1"
  (
    cd "$root"
    if find . -mindepth 1 ! -type f ! -type d -print -quit | grep -q .; then
      echo "Entree non reguliere interdite dans l'artefact: $root" >&2
      exit 1
    fi
    find . -type f ! -path './SHA256SUMS' -print0 \
      | LC_ALL=C sort -z \
      | xargs -0 -r sha256sum > SHA256SUMS
    [[ -s SHA256SUMS ]] || {
      echo "Manifeste SHA256 vide: $root" >&2
      exit 1
    }
    sha256sum --check --strict SHA256SUMS
  )
}

audit_shipping_payload()
{
  local payload_root="$1"
  local strings_file="$2"
  local payload_file
  local forbidden
  local -a forbidden_strings=(
    RicocheyBench
    RICOCHEY_BENCH_
    RicocheyAutoPilot
    RICOCHEY_AUTOPILOT
    RicocheyAudioQa
    RicocheyCapture
    RicocheyDifficulty
    RicocheyMobileUiPreview
    RicocheyQA
    AdminCodeHash
    AdminUnlock
    SubmitAdminCode
    ToggleAdminPanel
    TestAdminStage
    StepAdminStage
    DeactivateAdmin
    SetStageForAdmin
    SetQaCaptureState
    ConfigureQaEditorCaptureStage
    RestoreQaEditorCaptureStage
    "ADMIN LOCAL"
    "MODE ADMIN ACTIF"
    "CODE ADMIN"
    "CODE REFUSE"
    "Entrez le code de developpement"
    "GOD MODE"
    "VIES INFINIES"
  )

  : > "$strings_file"
  while IFS= read -r -d '' payload_file; do
    # TCHAR est UTF-32 sur Linux. Les trois encodages evitent qu'une chaine
    # Development passe parce que le controle ne lisait que l'ASCII/UTF-16.
    strings -a -e s "$payload_file" >> "$strings_file"
    strings -a -e l "$payload_file" >> "$strings_file"
    strings -a -e L "$payload_file" >> "$strings_file"
  done < <(find "$payload_root" -type f -print0 | LC_ALL=C sort -z)

  for forbidden in "${forbidden_strings[@]}"; do
    if grep -Fq -- "$forbidden" "$strings_file"; then
      echo "Marqueur Development interdit dans le Shipping: $forbidden" >&2
      return 1
    fi
  done
  rm -f -- "$strings_file"
}

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
REPO_DIR="$(cd "$PROJECT_DIR/../.." && pwd)"
ENGINE_ROOT="${UNREAL_ENGINE_ROOT:-$HOME/Applications/UnrealEngine-5.8/UE_5.8}"
UAT="$ENGINE_ROOT/Engine/Build/BatchFiles/RunUAT.sh"
EDITOR_CMD="$ENGINE_ROOT/Engine/Binaries/Linux/UnrealEditor-Cmd"
MASTER_RELEASE="${RICOCHEY_MASTER_RELEASE:-0}"
SURFACE_SOURCE_DIR="$PROJECT_DIR/SourceAssets/Surfaces/Generated"
SURFACE_SIZE="${RICOCHEY_SURFACE_SIZE:-4096}"
SMOKE_SCRIPT="$PROJECT_DIR/Scripts/smoke_shipping_linux.sh"

case "$MASTER_RELEASE" in
  0|1) ;;
  *) die "RICOCHEY_MASTER_RELEASE doit valoir 0 ou 1" ;;
esac
[[ "$SURFACE_SIZE" =~ ^[0-9]+$ ]] && (( SURFACE_SIZE > 0 )) \
  || die "RICOCHEY_SURFACE_SIZE doit etre un entier positif"

SKIP_VARIABLES=(
  RICOCHEY_SKIP_3D_REBUILD
  RICOCHEY_SKIP_SURFACE_REBUILD
  RICOCHEY_SKIP_VULKAN_VALIDATION
  RICOCHEY_SKIP_TESTS
  RICOCHEY_SKIP_SHIPPING_AUDIT
  RICOCHEY_SKIP_SHIPPING_SMOKE
)
for SKIP_VARIABLE in "${SKIP_VARIABLES[@]}"; do
  SKIP_VALUE="${!SKIP_VARIABLE-0}"
  case "$SKIP_VALUE" in
    0|1) ;;
    *) die "$SKIP_VARIABLE doit valoir 0 ou 1" ;;
  esac
  if [[ "$MASTER_RELEASE" == "1" && "$SKIP_VALUE" != "0" ]]; then
    die "$SKIP_VARIABLE est interdit avec RICOCHEY_MASTER_RELEASE=1"
  fi
done

if [[ "$MASTER_RELEASE" == "1" ]]; then
  # Refuse aussi tout nouveau contournement RICOCHEY_SKIP_* non encore connu
  # du script: un ajout futur ne doit jamais affaiblir silencieusement le gate.
  while IFS='=' read -r SKIP_VARIABLE SKIP_VALUE; do
    if [[ "$SKIP_VARIABLE" == RICOCHEY_SKIP_* && "$SKIP_VALUE" != "0" ]]; then
      die "$SKIP_VARIABLE est interdit avec RICOCHEY_MASTER_RELEASE=1"
    fi
  done < <(env | LC_ALL=C sort)
  (( SURFACE_SIZE >= 4096 )) \
    || die "un master release exige RICOCHEY_SURFACE_SIZE >= 4096"
  [[ -n "${RICOCHEY_SMOKE_DISPLAY:-}" ]] \
    || die "un master release exige RICOCHEY_SMOKE_DISPLAY (exemple: :1)"
fi

require_tool git
require_tool python3
require_tool cp
require_tool sha256sum
require_tool strings
require_tool sort
require_tool tee
require_tool xargs
require_tool timeout

git -C "$REPO_DIR" rev-parse --is-inside-work-tree >/dev/null 2>&1 \
  || die "le packaging doit etre lance depuis un depot Git"
GIT_SHA="$(git -C "$REPO_DIR" rev-parse --verify 'HEAD^{commit}')"
[[ "$GIT_SHA" =~ ^[0-9a-fA-F]{40}$ ]] || die "commit Git HEAD invalide"
if [[ "$MASTER_RELEASE" == "1" ]]; then
  assert_repo_clean "avant generation"
fi

RELEASE_TIMESTAMP="$(date -u +%Y%m%dT%H%M%SZ)"
if [[ "$MASTER_RELEASE" == "1" ]]; then
  RELEASE_FLAVOR="master"
else
  RELEASE_FLAVOR="dev"
fi
RELEASE_ID="${RELEASE_TIMESTAMP}-linux-${RELEASE_FLAVOR}-${GIT_SHA:0:12}"
RELEASES_DIR="${RICOCHEY_LINUX_RELEASES_DIR:-$REPO_DIR/out/unreal/releases}"
[[ "$RELEASES_DIR" == /* && "$RELEASES_DIR" != "/" ]] \
  || die "RICOCHEY_LINUX_RELEASES_DIR doit etre un chemin absolu non racine"

if [[ -n "${RICOCHEY_LINUX_ARCHIVE_DIR:-}" || -n "${RICOCHEY_LINUX_SYMBOLS_DIR:-}" ]]; then
  die "utiliser RICOCHEY_LINUX_RELEASES_DIR; les anciens chemins fixes ne garantissent pas un artefact frais"
fi

FINAL_RELEASE_DIR="$RELEASES_DIR/$RELEASE_ID"
[[ ! -e "$FINAL_RELEASE_DIR" ]] || die "artefact deja present: $FINAL_RELEASE_DIR"
mkdir -p -- "$RELEASES_DIR"
WORK_RELEASE_DIR="$(mktemp -d "$RELEASES_DIR/.${RELEASE_ID}.incoming.XXXXXX")"
WORK_ARCHIVE_DIR="$WORK_RELEASE_DIR/package"
UAT_ARCHIVE_ROOT="$WORK_RELEASE_DIR/.uat-archive"
WORK_SYMBOLS_DIR="$WORK_RELEASE_DIR/symbols"
WORK_SMOKE_DIR="$WORK_RELEASE_DIR/qa/shipping-smoke"
WORK_LOGS_DIR="$WORK_RELEASE_DIR/qa/logs"
VULKAN_VALIDATION_LOG="$PROJECT_DIR/Saved/Logs/RicocheyVulkanMaterialValidation-${RELEASE_ID}.log"
AUTOMATION_LOG="$WORK_LOGS_DIR/automation.log"
BUILDCOOKRUN_LOG="$WORK_LOGS_DIR/buildcookrun.log"
PUBLISHED=0

cleanup_release()
{
  local status=$?
  trap - EXIT
  if declare -F ricochey_unreal_lock_release >/dev/null 2>&1; then
    ricochey_unreal_lock_release
  fi
  if [[ "$PUBLISHED" != "1" && -n "${WORK_RELEASE_DIR:-}" && -d "$WORK_RELEASE_DIR" ]]; then
    rm -rf -- "$WORK_RELEASE_DIR"
  fi
  exit "$status"
}
trap cleanup_release EXIT

mkdir -p -- "$UAT_ARCHIVE_ROOT" "$WORK_SYMBOLS_DIR" "$WORK_LOGS_DIR"

# Le verrou englobe generation, imports, tests, cook et smoke Shipping. Aucun
# autre projet Unreal ne peut contaminer les preuves CPU/RSS/GPU de la machine.
source "$PROJECT_DIR/Scripts/ricochey_unreal_lock.sh" || exit $?

[[ -x "$UAT" ]] || die "RunUAT.sh introuvable: $UAT"
[[ -x "$EDITOR_CMD" ]] || die "UnrealEditor-Cmd introuvable: $EDITOR_CMD"

# Le kit 3D et les materiaux physiques sont generes de facon deterministe.
if ! skip_enabled RICOCHEY_SKIP_3D_REBUILD; then
  "$PROJECT_DIR/Scripts/build_3d_assets.sh"
fi

# Les 20 surfaces originales (BC/N/ORME) font partie du build reproductible.
if ! skip_enabled RICOCHEY_SKIP_SURFACE_REBUILD; then
  python3 "$PROJECT_DIR/Scripts/generate_surface_textures.py" \
    --output "$SURFACE_SOURCE_DIR" \
    --size "$SURFACE_SIZE"
fi

[[ -f "$SURFACE_SOURCE_DIR/manifest.json" ]] \
  || die "manifeste PBR absent: $SURFACE_SOURCE_DIR/manifest.json"

"$EDITOR_CMD" "$PROJECT_DIR/Ricochey.uproject" \
  -run=pythonscript \
  -script="$PROJECT_DIR/Scripts/create_materials.py" \
  -unattended -nop4 -nosplash -NullRHI -NoSound

"$EDITOR_CMD" "$PROJECT_DIR/Ricochey.uproject" \
  -run=pythonscript \
  -script="$PROJECT_DIR/Scripts/import_surface_textures.py" \
  -unattended -nop4 -nosplash -NullRHI -NoSound

"$EDITOR_CMD" "$PROJECT_DIR/Ricochey.uproject" \
  -run=pythonscript \
  -script="$PROJECT_DIR/Scripts/import_3d_assets.py" \
  -unattended -nop4 -nosplash -NullRHI -NoSound

# NullRHI ne compile pas la permutation Vulkan Linux. Ce boot court exerce le
# vrai chemin SM6 avant le cook et utilise un log unique, jamais un log stale.
if ! skip_enabled RICOCHEY_SKIP_VULKAN_VALIDATION; then
  if command -v nvidia-smi >/dev/null 2>&1; then
    FREE_VRAM_MB="$(nvidia-smi --query-gpu=memory.free --format=csv,noheader,nounits | head -n 1 | tr -d ' ')"
    if [[ "$FREE_VRAM_MB" =~ ^[0-9]+$ ]] && (( FREE_VRAM_MB < 12000 )); then
      die "VRAM libre insuffisante pour la validation Vulkan: ${FREE_VRAM_MB} MiB"
    fi
  fi
  rm -f -- "$VULKAN_VALIDATION_LOG"
  timeout 90 "$EDITOR_CMD" "$PROJECT_DIR/Ricochey.uproject" \
    -game -vulkan -RenderOffscreen -RicocheyUltra \
    -unattended -nop4 -nosplash -NoSound \
    -ExecCmds="Quit" \
    -log="$(basename "$VULKAN_VALIDATION_LOG")" \
    || die "demarrage Vulkan de validation en echec"
  [[ -s "$VULKAN_VALIDATION_LOG" ]] \
    || die "log Vulkan frais absent: $VULKAN_VALIDATION_LOG"
  if grep -Eqi \
    "Failed to compile Material|Default Material will be used in game|Fatal error|LowLevelFatalError|Out of memory|Segmentation fault" \
    "$VULKAN_VALIDATION_LOG"; then
    grep -Ei \
      "Failed to compile Material|Default Material will be used in game|Fatal error|LowLevelFatalError|Out of memory|Segmentation fault" \
      "$VULKAN_VALIDATION_LOG" >&2 || true
    die "validation Vulkan invalide; voir $VULKAN_VALIDATION_LOG"
  fi
  if grep -Fq "RICOCHEY_ULTRA_PROFILE_STATUS status=ERROR" "$VULKAN_VALIDATION_LOG"; then
    die "readback Ultra en erreur; voir $VULKAN_VALIDATION_LOG"
  fi
  if [[ "$MASTER_RELEASE" == "1" ]] \
    && ! grep -Fq "RICOCHEY_ULTRA_PROFILE_STATUS status=OK" "$VULKAN_VALIDATION_LOG"; then
    die "marqueur de readback Ultra OK absent du boot Vulkan master"
  fi
  cp -- "$VULKAN_VALIDATION_LOG" "$WORK_LOGS_DIR/vulkan-material-validation.log"
fi

if ! skip_enabled RICOCHEY_SKIP_TESTS; then
  "$EDITOR_CMD" "$PROJECT_DIR/Ricochey.uproject" \
    -unattended -nop4 -nosplash -NullRHI -NoSound \
    -ExecCmds="Automation RunTests Ricochey; Quit" \
    -TestExit="Automation Test Queue Empty" \
    2>&1 | tee "$AUTOMATION_LOG"
fi

if [[ "$MASTER_RELEASE" == "1" ]]; then
  assert_repo_clean "apres generation/imports/tests"
fi

# Un ancien ue.projectstore Zen suffit a faire relire un oplog mort au staging,
# meme si le cook courant n'utilise pas Zen. Le package est donc toujours bati
# depuis des sorties Cook/Stage vides, explicitement bornees sous le projet.
reset_generated_directory "$PROJECT_DIR/Saved/Cooked/Linux"
reset_generated_directory "$PROJECT_DIR/Saved/StagedBuilds/Linux"
reset_generated_directory "$PROJECT_DIR/Intermediate/Staging"

"$UAT" BuildCookRun \
  -project="$PROJECT_DIR/Ricochey.uproject" \
  -target=Ricochey \
  -noP4 \
  -platform=Linux \
  -clientconfig=Shipping \
  -build \
  -cook \
  -stage \
  -pak \
  -iostore \
  -archive \
  -archivedirectory="$UAT_ARCHIVE_ROOT" \
  -utf8output \
  2>&1 | tee "$BUILDCOOKRUN_LOG"

# UAT ajoute toujours le FinalCookPlatform (Linux) au chemin d'archive.
# Normaliser ce niveau dans package/ rend le launcher stable et refuse toute
# autre sortie inattendue plutot que de chercher recursivement un vieux build.
UAT_PLATFORM_ARCHIVE="$UAT_ARCHIVE_ROOT/Linux"
[[ -d "$UAT_PLATFORM_ARCHIVE" ]] \
  || die "archive UAT Linux fraiche absente: $UAT_PLATFORM_ARCHIVE"
[[ ! -e "$WORK_ARCHIVE_DIR" ]] \
  || die "destination package deja presente avant normalisation"
mv -T -- "$UAT_PLATFORM_ARCHIVE" "$WORK_ARCHIVE_DIR"
rmdir -- "$UAT_ARCHIVE_ROOT" \
  || die "sortie UAT inattendue hors du sous-dossier Linux"

LAUNCHER="$WORK_ARCHIVE_DIR/Ricochey.sh"
EXECUTABLE="$WORK_ARCHIVE_DIR/Ricochey/Binaries/Linux/Ricochey-Linux-Shipping"
[[ -x "$LAUNCHER" && -x "$EXECUTABLE" ]] \
  || die "launcher ou executable Linux Shipping absent de l'archive fraiche"

# Conserver les symboles avec leur chemin relatif pour eviter toute collision
# de basename, mais ne jamais les laisser dans le telechargement joueur.
SYMBOL_COUNT=0
while IFS= read -r -d '' SYMBOL_FILE; do
  SYMBOL_RELATIVE="${SYMBOL_FILE#"$WORK_ARCHIVE_DIR"/}"
  mkdir -p -- "$WORK_SYMBOLS_DIR/$(dirname "$SYMBOL_RELATIVE")"
  mv -- "$SYMBOL_FILE" "$WORK_SYMBOLS_DIR/$SYMBOL_RELATIVE"
  SYMBOL_COUNT=$((SYMBOL_COUNT + 1))
done < <(
  find "$WORK_ARCHIVE_DIR" -type f \( -name '*.debug' -o -name '*.sym' \) \
    -print0 | LC_ALL=C sort -z
)
if [[ -f "$WORK_ARCHIVE_DIR/Manifest_DebugFiles_Linux.txt" ]]; then
  mv -- "$WORK_ARCHIVE_DIR/Manifest_DebugFiles_Linux.txt" "$WORK_SYMBOLS_DIR/"
  SYMBOL_COUNT=$((SYMBOL_COUNT + 1))
fi
if [[ "$MASTER_RELEASE" == "1" && "$SYMBOL_COUNT" -eq 0 ]]; then
  die "aucun symbole Shipping separe; diagnostic du master release impossible"
fi
if find "$WORK_ARCHIVE_DIR" -type f \( -name '*.debug' -o -name '*.sym' \) -print -quit | grep -q .; then
  die "des symboles de debug restent dans le paquet joueur"
fi

if ! skip_enabled RICOCHEY_SKIP_SHIPPING_AUDIT; then
  audit_shipping_payload "$WORK_ARCHIVE_DIR" "$WORK_RELEASE_DIR/.shipping-strings"
fi

if ! skip_enabled RICOCHEY_SKIP_SHIPPING_SMOKE; then
  [[ -x "$SMOKE_SCRIPT" ]] || die "smoke Shipping introuvable/non executable: $SMOKE_SCRIPT"
  "$SMOKE_SCRIPT" \
    --archive "$WORK_ARCHIVE_DIR" \
    --output "$WORK_SMOKE_DIR" \
    --display "${RICOCHEY_SMOKE_DISPLAY:-${DISPLAY:-}}" \
    --seconds "${RICOCHEY_SMOKE_SECONDS:-20}"
  SMOKE_STATUS="passed"
else
  SMOKE_STATUS="skipped"
fi

cat > "$WORK_RELEASE_DIR/RELEASE_METADATA.txt" <<EOF
schema=1
project=Ricochey
platform=Linux
configuration=Shipping
release_id=$RELEASE_ID
created_utc=$RELEASE_TIMESTAMP
git_commit=$GIT_SHA
git_tree_clean=$MASTER_RELEASE
master_release=$MASTER_RELEASE
surface_size=$SURFACE_SIZE
shipping_smoke=$SMOKE_STATUS
EOF

# Chaque sous-paquet est autonome, puis le manifeste racine couvre aussi les
# manifests imbriques, les preuves du smoke et les metadonnees. Seul le
# SHA256SUMS racine s'exclut lui-meme, impossibilite cryptographique habituelle.
write_sha256_manifest "$WORK_ARCHIVE_DIR"
if find "$WORK_SYMBOLS_DIR" -type f -print -quit | grep -q .; then
  write_sha256_manifest "$WORK_SYMBOLS_DIR"
fi
write_sha256_manifest "$WORK_RELEASE_DIR"

mv -T -- "$WORK_RELEASE_DIR" "$FINAL_RELEASE_DIR"
PUBLISHED=1
if declare -F ricochey_unreal_lock_release >/dev/null 2>&1; then
  ricochey_unreal_lock_release
fi
trap - EXIT

echo "Artefact Linux date publie: $FINAL_RELEASE_DIR"
echo "Paquet joueur: $FINAL_RELEASE_DIR/package"
echo "Symboles: $FINAL_RELEASE_DIR/symbols"
echo "Preuve smoke Shipping: $FINAL_RELEASE_DIR/qa/shipping-smoke"
echo "Commit: $GIT_SHA"
echo "Master release: $MASTER_RELEASE"
