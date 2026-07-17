#!/bin/zsh
set -euo pipefail

PROJECT_DIR="${0:A:h:h}"
REPO_DIR="${PROJECT_DIR:h:h}"
ENGINE_ROOT="${UNREAL_ENGINE_ROOT:-/Users/Shared/Epic Games/UE_5.8}"
UAT="$ENGINE_ROOT/Engine/Build/BatchFiles/RunUAT.sh"
ARCHIVE_DIR="${RICOCHEY_MAC_ARCHIVE_DIR:-$REPO_DIR/out/unreal/macos}"

if [[ ! -x "$UAT" ]]; then
  print -u2 "RunUAT.sh introuvable: $UAT"
  exit 1
fi

mkdir -p "$ARCHIVE_DIR"
"$UAT" BuildCookRun \
  -project="$PROJECT_DIR/Ricochey.uproject" \
  -target=Ricochey \
  -noP4 \
  -platform=Mac \
  -architecture=arm64 \
  -clientconfig=Shipping \
  -build \
  -cook \
  -stage \
  -pak \
  -iostore \
  -archive \
  -archivedirectory="$ARCHIVE_DIR" \
  -utf8output

APP="$(find "$ARCHIVE_DIR" -maxdepth 4 -type d -name 'Ricochey.app' -print -quit)"
if [[ -z "$APP" || ! -d "$APP/Contents" ]]; then
  print -u2 "Bundle Ricochey.app absent ou incomplet dans $ARCHIVE_DIR"
  exit 1
fi
if ! find "$APP" -type f -name '*.utoc' -print -quit | grep -q .; then
  print -u2 "Conteneurs IoStore absents du bundle macOS."
  exit 1
fi

codesign --verify --deep --strict --verbose=2 "$APP"
print "Archive macOS prete: $APP"
