#!/usr/bin/env bash
set -euo pipefail

if [[ $# -lt 2 || $# -gt 3 ]]; then
  echo "Usage: $0 SOURCE.glb ASSET_NAME [TARGET_HEIGHT_CM]" >&2
  exit 2
fi

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BLENDER_BIN="${BLENDER_BIN:-$(command -v blender || true)}"
SOURCE="$1"
NAME="$2"
TARGET_HEIGHT="${3:-180}"
OUTPUT_DIR="${RICOCHEY_RODIN_OUTPUT_DIR:-$PROJECT_DIR/SourceAssets/Incoming/$NAME/export}"

if [[ -z "$BLENDER_BIN" || ! -x "$BLENDER_BIN" ]]; then
  echo "Blender introuvable. Definir BLENDER_BIN ou installer Blender." >&2
  exit 1
fi
if [[ ! -f "$SOURCE" ]]; then
  echo "Source Rodin introuvable: $SOURCE" >&2
  exit 1
fi

mkdir -p "$OUTPUT_DIR"
"$BLENDER_BIN" --background --factory-startup \
  --python "$PROJECT_DIR/SourceAssets/Tools/normalize_rodin_static.py" \
  -- \
  --input "$SOURCE" \
  --output "$OUTPUT_DIR" \
  --name "$NAME" \
  --target-height-cm "$TARGET_HEIGHT"

echo "Asset Rodin normalise: $OUTPUT_DIR"
