#!/bin/zsh
set -euo pipefail

PROJECT_DIR="${0:A:h:h}"
REPO_DIR="${PROJECT_DIR:h:h}"
ENGINE_ROOT="${UNREAL_ENGINE_ROOT:-/Users/Shared/Epic Games/UE_5.8}"
UAT="$ENGINE_ROOT/Engine/Build/BatchFiles/RunUAT.sh"
ARCHIVE_DIR="${RICOCHEY_IOS_ARCHIVE_DIR:-$REPO_DIR/out/unreal/ios}"
CONFIGURATION="${RICOCHEY_IOS_CONFIGURATION:-Development}"

if [[ ! -x "$UAT" ]]; then
  print -u2 "RunUAT.sh introuvable: $UAT"
  exit 1
fi
if [[ "$CONFIGURATION" != "Development" && "$CONFIGURATION" != "Shipping" ]]; then
  print -u2 "RICOCHEY_IOS_CONFIGURATION doit valoir Development ou Shipping."
  exit 2
fi

args=(
  BuildCookRun
  -project="$PROJECT_DIR/Ricochey.uproject"
  -target=Ricochey
  -noP4
  -platform=IOS
  -clientconfig="$CONFIGURATION"
  -build
  -cook
  -stage
  -pak
  -iostore
  -package
  -archive
  -archivedirectory="$ARCHIVE_DIR"
  -utf8output
)
if [[ "${RICOCHEY_IOS_DISTRIBUTION:-0}" == "1" ]]; then
  args+=(-distribution)
fi

mkdir -p "$ARCHIVE_DIR"
"$UAT" "${args[@]}"

IPA="$(find "$ARCHIVE_DIR" -type f -name '*.ipa' -print -quit)"
if [[ -z "$IPA" ]]; then
  print -u2 "IPA absente de $ARCHIVE_DIR. Verifier certificat, profil et Team Xcode."
  exit 1
fi
print "Archive iOS prete: $IPA"
