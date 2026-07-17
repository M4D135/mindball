#!/usr/bin/env bash
set -Eeuo pipefail

ROOT="${UNREAL_INSTALL_ROOT:-$HOME/Applications/UnrealEngine-5.8}"
DOWNLOADS="$ROOT/downloads"
ZIP="${UNREAL_LINUX_ZIP:-$DOWNLOADS/Linux_Unreal_Engine_5.8.0.zip}"
INSTALL_DIR="${UNREAL_ENGINE_ROOT:-$ROOT/UE_5.8}"
DOWNLOAD_PID_FILE="$DOWNLOADS/ue58-download.pid"
INSTALL_LOG="$DOWNLOADS/ue58-install.log"
STATUS_FILE="$DOWNLOADS/ue58-install.status"
STAGING="$ROOT/UE_5.8.extracting.$$"

mkdir -p "$DOWNLOADS"
exec > >(tee -a "$INSTALL_LOG") 2>&1

set_status() {
  printf '%s\n' "$1" > "$STATUS_FILE"
  printf '[Ricochey UE] %s\n' "$1"
}

verify_install() {
  local editor="$INSTALL_DIR/Engine/Binaries/Linux/UnrealEditor"
  local missing_libraries
  missing_libraries="$(ldd "$editor" | awk '/not found/ {print}')"
  if [[ -n "$missing_libraries" ]]; then
    printf '%s\n' "$missing_libraries"
    set_status "error:shared-library-missing"
    return 1
  fi
  if [[ ! -s "$INSTALL_DIR/Engine/Build/Build.version" ]]; then
    set_status "error:build-version-missing"
    return 1
  fi
}

cleanup() {
  if [[ -d "$STAGING" ]]; then
    rm -rf -- "$STAGING"
  fi
}
trap cleanup EXIT

if [[ -x "$INSTALL_DIR/Engine/Binaries/Linux/UnrealEditor" ]]; then
  verify_install
  set_status "ready"
  exit 0
fi

if [[ -s "$DOWNLOAD_PID_FILE" ]]; then
  download_pid="$(<"$DOWNLOAD_PID_FILE")"
  while kill -0 "$download_pid" 2>/dev/null; do
    bytes="$(stat -c %s "$ZIP" 2>/dev/null || printf 0)"
    set_status "downloading:$bytes"
    sleep 20
  done
fi

if [[ ! -s "$ZIP" ]]; then
  set_status "error:archive-missing"
  exit 1
fi

set_status "checking-archive"
unzip -tq "$ZIP"

if [[ -e "$INSTALL_DIR" ]]; then
  set_status "error:install-path-already-exists"
  exit 1
fi

set_status "extracting"
mkdir -p "$STAGING"
unzip -q "$ZIP" -d "$STAGING"

candidate="$STAGING"
if [[ ! -x "$candidate/Engine/Binaries/Linux/UnrealEditor" ]]; then
  editor="$(find "$STAGING" -mindepth 2 -maxdepth 6 -type f -path '*/Engine/Binaries/Linux/UnrealEditor' -print -quit)"
  if [[ -z "$editor" ]]; then
    set_status "error:editor-not-found-in-archive"
    exit 1
  fi
  candidate="${editor%/Engine/Binaries/Linux/UnrealEditor}"
fi

mv "$candidate" "$INSTALL_DIR"

if [[ ! -x "$INSTALL_DIR/Engine/Binaries/Linux/UnrealEditor" ]]; then
  set_status "error:editor-not-executable"
  exit 1
fi

set_status "verifying"
verify_install
set_status "ready"
