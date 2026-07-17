#!/usr/bin/env bash
set -euo pipefail

ENGINE_ROOT="${UNREAL_ENGINE_ROOT:-$HOME/Applications/UnrealEngine-5.8/UE_5.8}"
VERSION="8.7.0"
ARCHIVE_NAME="UE5.8_DLSS4.5_Plugin_v${VERSION}.zip"
DOWNLOAD_DIR="${NVIDIA_DLSS_DOWNLOAD_DIR:-$HOME/Downloads/nvidia-unreal}"
ARCHIVE="$DOWNLOAD_DIR/$ARCHIVE_NAME"
DEST="$ENGINE_ROOT/Engine/Plugins/Marketplace/NVIDIA/DLSS-$VERSION"
URL="${NVIDIA_DLSS_URL:-https://developer.nvidia.com/downloads/assets/gameworks/downloads/secure/dlss/UE-DLSS-5.8/2026.07.02_UE5.8_DLSS4.5_Plugin_v8.7.0.zip}"
EXPECTED_SHA256="1f755e103fa33b60deb25a5708ff13f505f97275e775d54ee10401dca58d102a"

if [[ -f "$DEST/Plugins/DLSS/DLSS.uplugin" ]]; then
  echo "DLSS $VERSION deja installe: $DEST"
  exit 0
fi
if [[ ! -d "$ENGINE_ROOT/Engine/Plugins" ]]; then
  echo "Installation Unreal invalide: $ENGINE_ROOT" >&2
  exit 1
fi

mkdir -p "$DOWNLOAD_DIR" "$(dirname "$DEST")"
if [[ ! -f "$ARCHIVE" ]]; then
  curl -L --fail --retry 3 --progress-bar "$URL" -o "$ARCHIVE"
fi
printf '%s  %s\n' "$EXPECTED_SHA256" "$ARCHIVE" | sha256sum --check --status
unzip -tq "$ARCHIVE"

STAGING="$(mktemp -d "${TMPDIR:-/tmp}/ricochey-dlss.XXXXXX")"
trap 'rm -rf "$STAGING"' EXIT
unzip -q "$ARCHIVE" 'Plugins/*' -d "$STAGING"
mv "$STAGING" "$DEST"
trap - EXIT

echo "DLSS 4.5 UE 5.8 installe: $DEST"
echo "Ce paquet NVIDIA est Win64 : Linux continue en Vulkan HWRT + TSR 200 %."
