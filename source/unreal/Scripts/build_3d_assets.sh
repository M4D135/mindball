#!/usr/bin/env bash
set -euo pipefail

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BLENDER_BIN="${BLENDER_BIN:-$(command -v blender || true)}"
OUTPUT_DIR="${RICOCHEY_3D_OUTPUT_DIR:-$PROJECT_DIR/SourceAssets/RicocheyKit/Generated}"
DEFAULT_OUTPUT_DIR="$PROJECT_DIR/SourceAssets/RicocheyKit/Generated"
STATE_TOOL="$PROJECT_DIR/Scripts/ricochey_3d_source_state.py"

if [[ -z "$BLENDER_BIN" || ! -x "$BLENDER_BIN" ]]; then
  echo "Blender introuvable. Definir BLENDER_BIN ou installer Blender." >&2
  exit 1
fi

if [[ "$OUTPUT_DIR" == "$DEFAULT_OUTPUT_DIR" ]] \
  && python3 "$STATE_TOOL" check --blender "$BLENDER_BIN" --output "$OUTPUT_DIR"; then
  python3 "$PROJECT_DIR/Scripts/validate_3d_assets.py" --root "$OUTPUT_DIR"
  echo "RICOCHEY_3D_SOURCES_UP_TO_DATE"
  echo "Kit 3D Ricochey pret: $OUTPUT_DIR"
  exit 0
fi

mkdir -p "$OUTPUT_DIR"
# Le paquet Blender Ubuntu cherche sa bibliothèque Draco même quand la
# compression est explicitement désactivée. Il exporte correctement le GLB mais
# imprime une fausse ligne ERROR ; on filtre uniquement ce diagnostic connu.
"$BLENDER_BIN" --background --factory-startup \
  --python "$PROJECT_DIR/SourceAssets/RicocheyKit/generate_ricochey_kit.py" \
  -- --output "$OUTPUT_DIR" 2>&1 \
  | sed '/Draco mesh compression is not available because library could not be found/d'

python3 "$PROJECT_DIR/Scripts/validate_3d_assets.py" --root "$OUTPUT_DIR"
if [[ "$OUTPUT_DIR" == "$DEFAULT_OUTPUT_DIR" ]]; then
  python3 "$STATE_TOOL" write --blender "$BLENDER_BIN" --output "$OUTPUT_DIR"
fi
echo "Kit 3D Ricochey pret: $OUTPUT_DIR"
