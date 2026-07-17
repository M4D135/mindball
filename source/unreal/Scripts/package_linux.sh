#!/usr/bin/env bash
set -euo pipefail

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
REPO_DIR="$(cd "$PROJECT_DIR/../.." && pwd)"
ENGINE_ROOT="${UNREAL_ENGINE_ROOT:-$HOME/Applications/UnrealEngine-5.8/UE_5.8}"
UAT="$ENGINE_ROOT/Engine/Build/BatchFiles/RunUAT.sh"
EDITOR_CMD="$ENGINE_ROOT/Engine/Binaries/Linux/UnrealEditor-Cmd"
ARCHIVE_DIR="${RICOCHEY_LINUX_ARCHIVE_DIR:-$REPO_DIR/out/unreal/linux}"
SYMBOLS_DIR="${RICOCHEY_LINUX_SYMBOLS_DIR:-$REPO_DIR/out/unreal/linux-symbols}"
SURFACE_SOURCE_DIR="$PROJECT_DIR/SourceAssets/Surfaces/Generated"
SURFACE_SIZE="${RICOCHEY_SURFACE_SIZE:-1024}"
VULKAN_VALIDATION_LOG="$PROJECT_DIR/Saved/Logs/RicocheyVulkanMaterialValidation.log"

if [[ ! -x "$UAT" ]]; then
  echo "RunUAT.sh introuvable: $UAT" >&2
  exit 1
fi
if [[ ! -x "$EDITOR_CMD" ]]; then
  echo "UnrealEditor-Cmd introuvable: $EDITOR_CMD" >&2
  exit 1
fi

# Le kit 3D et les materiaux physiques sont generes de facon deterministe.
# Un clone propre ne depend donc jamais d'un asset oublie sur une machine de QA.
if [[ "${RICOCHEY_SKIP_3D_REBUILD:-0}" != "1" ]]; then
  "$PROJECT_DIR/Scripts/build_3d_assets.sh"
fi

# Les 20 surfaces originales (BC/N/ORME) font partie du build reproductible.
# Ce garde-fou permet des iterations QA rapides sans rendre le clone propre incomplet.
if [[ "${RICOCHEY_SKIP_SURFACE_REBUILD:-0}" != "1" ]]; then
  python3 "$PROJECT_DIR/Scripts/generate_surface_textures.py" \
    --output "$SURFACE_SOURCE_DIR" \
    --size "$SURFACE_SIZE"
fi

if [[ ! -f "$SURFACE_SOURCE_DIR/manifest.json" ]]; then
  echo "Manifeste PBR absent: $SURFACE_SOURCE_DIR/manifest.json" >&2
  exit 1
fi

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

# NullRHI does not compile the Linux Vulkan shader permutation.  A broken
# material can therefore look valid during import and silently turn black in
# game.  This short off-screen boot exercises the real SM6 path before cooking.
if [[ "${RICOCHEY_SKIP_VULKAN_VALIDATION:-0}" != "1" ]]; then
  if command -v nvidia-smi >/dev/null 2>&1; then
    FREE_VRAM_MB="$(nvidia-smi --query-gpu=memory.free --format=csv,noheader,nounits | head -n 1 | tr -d ' ')"
    if [[ "$FREE_VRAM_MB" =~ ^[0-9]+$ ]] && (( FREE_VRAM_MB < 12000 )); then
      echo "VRAM libre insuffisante pour la validation Vulkan: ${FREE_VRAM_MB} MiB" >&2
      echo "Decharger le gros modele Ollama de code, sans arreter bge-m3/KBZA, puis relancer." >&2
      exit 1
    fi
  fi
  if ! timeout 90 "$EDITOR_CMD" "$PROJECT_DIR/Ricochey.uproject" \
    -game -vulkan -RenderOffscreen \
    -unattended -nop4 -nosplash -NoSound \
    -ExecCmds="Quit" \
    -log="$(basename "$VULKAN_VALIDATION_LOG")"; then
    echo "Demarrage Vulkan de validation en echec" >&2
    exit 1
  fi
  if grep -Eq \
    "Failed to compile Material|Default Material will be used in game|Fatal error|Out of memory" \
    "$VULKAN_VALIDATION_LOG"; then
    echo "Validation Vulkan invalide; voir $VULKAN_VALIDATION_LOG" >&2
    grep -E \
      "Failed to compile Material|Default Material will be used in game|Fatal error|Out of memory" \
      "$VULKAN_VALIDATION_LOG" >&2
    exit 1
  fi
fi

if [[ "${RICOCHEY_SKIP_TESTS:-0}" != "1" ]]; then
  "$EDITOR_CMD" "$PROJECT_DIR/Ricochey.uproject" \
    -unattended -nop4 -nosplash -NullRHI -NoSound \
    -ExecCmds="Automation RunTests Ricochey; Quit" \
    -TestExit="Automation Test Queue Empty"
fi

mkdir -p "$ARCHIVE_DIR"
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
  -archivedirectory="$ARCHIVE_DIR" \
  -utf8output

LAUNCHER="$ARCHIVE_DIR/Ricochey.sh"
EXECUTABLE="$ARCHIVE_DIR/Ricochey/Binaries/Linux/Ricochey-Linux-Shipping"
if [[ ! -x "$LAUNCHER" || ! -x "$EXECUTABLE" ]]; then
  echo "Launcher ou executable Linux Ricochey absent de $ARCHIVE_DIR" >&2
  exit 1
fi

# Les symboles sont indispensables au diagnostic interne, mais n'ont rien a
# faire dans le telechargement joueur.  UAT les archive par defaut sous Linux;
# on les conserve donc dans un paquet separe au lieu de les supprimer.
mkdir -p "$SYMBOLS_DIR"
while IFS= read -r -d '' SYMBOL_FILE; do
  mv -f "$SYMBOL_FILE" "$SYMBOLS_DIR/"
done < <(
  find "$ARCHIVE_DIR/Ricochey/Binaries/Linux" -maxdepth 1 -type f \
    \( -name '*.debug' -o -name '*.sym' \) -print0
)
if [[ -f "$ARCHIVE_DIR/Manifest_DebugFiles_Linux.txt" ]]; then
  mv -f "$ARCHIVE_DIR/Manifest_DebugFiles_Linux.txt" "$SYMBOLS_DIR/"
fi

# Un oubli de garde UE_BUILD_SHIPPING ne doit jamais exposer les outils de
# David.  Chercher les identifiants Ricochey precis evite les faux positifs des
# bibliotheques moteur qui utilisent parfois le mot generique "admin".
if [[ "${RICOCHEY_SKIP_SHIPPING_AUDIT:-0}" != "1" ]]; then
  FORBIDDEN_SHIPPING_STRINGS=(
    RicocheyAudioQa
    RicocheyAudioQaStage
    RicocheyCaptureSet
    RicocheyCaptureExit
    "GOD MODE · VIES INFINIES"
    "ADMIN · GOD"
    "ADMIN LOCAL"
    "MODE ADMIN ACTIF"
    "CODE ADMIN"
    AdminUnlock
    SubmitAdminCode
    ToggleAdminPanel
  )
  SHIPPING_STRINGS_FILE="$(mktemp)"
  trap 'rm -f "$SHIPPING_STRINGS_FILE"' EXIT
  strings -a "$EXECUTABLE" > "$SHIPPING_STRINGS_FILE"
  strings -a -el "$EXECUTABLE" >> "$SHIPPING_STRINGS_FILE"
  for FORBIDDEN in "${FORBIDDEN_SHIPPING_STRINGS[@]}"; do
    if grep -Fq "$FORBIDDEN" "$SHIPPING_STRINGS_FILE"; then
      echo "Chaine Development interdite dans le Shipping: $FORBIDDEN" >&2
      exit 1
    fi
  done
  rm -f "$SHIPPING_STRINGS_FILE"
  trap - EXIT
fi

(
  cd "$ARCHIVE_DIR"
  sha256sum \
    Ricochey.sh \
    Ricochey/Binaries/Linux/Ricochey-Linux-Shipping \
    Ricochey/Content/Paks/*.pak \
    Ricochey/Content/Paks/*.ucas \
    Ricochey/Content/Paks/*.utoc \
    > SHA256SUMS
  sha256sum -c SHA256SUMS
)

echo "Archive Linux prete: $ARCHIVE_DIR"
echo "Launcher: $LAUNCHER"
echo "Symboles de diagnostic separes: $SYMBOLS_DIR"
