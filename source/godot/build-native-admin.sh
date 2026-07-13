#!/bin/bash
# Construit les variantes natives Debug contenant l'atelier Admin.
# Ces artefacts restent locaux et ne doivent jamais être signés pour diffusion.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TARGET="all"
SKIP_TESTS=false
GODOT_BIN="${GODOT:-}"

usage() {
	printf 'Usage: %s [all|macos|ios] [--skip-tests]\n' "$(basename "$0")"
}

for arg in "$@"; do
	case "$arg" in
		all|macos|ios) TARGET="$arg" ;;
		--skip-tests) SKIP_TESTS=true ;;
		-h|--help) usage; exit 0 ;;
		*) printf 'Argument inconnu : %s\n' "$arg" >&2; usage >&2; exit 2 ;;
	esac
done

if [[ -z "$GODOT_BIN" ]]; then
	for candidate in \
		"$HOME/bin/godot" \
		"$(command -v godot 2>/dev/null || true)" \
		"$(command -v godot4 2>/dev/null || true)" \
		"/Applications/Godot.app/Contents/MacOS/Godot"; do
		if [[ -n "$candidate" && -x "$candidate" ]]; then
			GODOT_BIN="$candidate"
			break
		fi
	done
fi

if [[ -z "$GODOT_BIN" || ! -x "$GODOT_BIN" ]]; then
	printf 'Godot introuvable. Définis GODOT=/chemin/vers/Godot.\n' >&2
	exit 2
fi

cd "$ROOT"
if [[ "$SKIP_TESTS" == false ]]; then
	./run-tests.sh
fi

export_debug() {
	local preset="$1"
	local output="$2"
	mkdir -p "$(dirname "$output")"
	printf '\n==> Export Debug %s\n' "$preset"
	"$GODOT_BIN" --headless --quiet --path "$ROOT" --export-debug "$preset" "$output"
}

verify_admin_artifact() {
	"$ROOT/verify-admin-artifact.sh" admin "$1"
}

remove_unused_ios_permissions() {
	local plist="$1"
	local key
	test -f "$plist"
	for key in NSCameraUsageDescription NSMicrophoneUsageDescription NSPhotoLibraryUsageDescription NSPhotoLibraryAddUsageDescription; do
		if /usr/libexec/PlistBuddy -c "Print :$key" "$plist" >/dev/null 2>&1; then
			/usr/libexec/PlistBuddy -c "Delete :$key" "$plist"
		fi
	done
	/usr/bin/plutil -lint "$plist"
}

validate_ios_privacy() {
	local manifest="$1"
	test -f "$manifest"
	/usr/bin/plutil -lint "$manifest"
	[[ "$(/usr/bin/plutil -extract NSPrivacyTracking raw -o - "$manifest")" == "false" ]]
	if /usr/libexec/PlistBuddy -c 'Print :NSPrivacyCollectedDataTypes' "$manifest" >/dev/null 2>&1; then
		printf 'Le build Admin sans collecte ne doit pas déclarer NSPrivacyCollectedDataTypes.\n' >&2
		exit 1
	fi
}

build_macos_admin() {
	local output_root="$ROOT/build-macos-admin"
	local app="$output_root/RicocheyAdmin.app"
	rm -rf "$app"
	export_debug "macOS Admin" "$app"

	local executable_name
	executable_name="$(/usr/libexec/PlistBuddy -c 'Print :CFBundleExecutable' "$app/Contents/Info.plist")"
	local binary="$app/Contents/MacOS/$executable_name"
	local pck
	pck="$(find "$app/Contents/Resources" -maxdepth 1 -name '*.pck' -print -quit)"
	test -x "$binary"
	test -n "$pck"
	verify_admin_artifact "$pck"
	/usr/bin/lipo "$binary" -verify_arch x86_64 arm64
	[[ "$(/usr/libexec/PlistBuddy -c 'Print :CFBundleIdentifier' "$app/Contents/Info.plist")" == "com.m4d135.ricochey.admin" ]]
	printf 'App macOS Admin universelle validée : %s\n' "$app"
}

build_ios_admin() {
	if [[ "$(uname -s)" != "Darwin" ]]; then
		printf 'La cible iOS Admin requiert macOS et Xcode.\n' >&2
		exit 2
	fi

	local output_root="$ROOT/build-ios-admin"
	local project="$output_root/RicocheyAdmin.xcodeproj"
	local source_dir="$output_root/RicocheyAdmin"
	local pck="$output_root/RicocheyAdmin.pck"
	local derived="$output_root/dd-debug"
	local log="$output_root/xcode-debug.log"
	rm -rf "$project" "$source_dir" "$pck" "$output_root/PrivacyInfo.xcprivacy" "$derived" "$log"
	export_debug "iOS Admin" "$project"

	verify_admin_artifact "$pck"
	remove_unused_ios_permissions "$source_dir/RicocheyAdmin-Info.plist"
	validate_ios_privacy "$output_root/PrivacyInfo.xcprivacy"
	if /usr/libexec/PlistBuddy -c 'Print :com.apple.developer.game-center' "$source_dir/RicocheyAdmin.entitlements" >/dev/null 2>&1; then
		printf 'Le build iOS Admin local ne doit pas demander Game Center.\n' >&2
		exit 1
	fi

	printf '\n==> Compilation Xcode Debug iOS Admin arm64 (sans signature)\n'
	/usr/bin/xcodebuild -quiet \
		-project "$project" \
		-scheme RicocheyAdmin \
		-configuration Debug \
		-sdk iphoneos \
		-destination 'generic/platform=iOS' \
		-derivedDataPath "$derived" \
		CODE_SIGNING_ALLOWED=NO \
		CODE_SIGNING_REQUIRED=NO \
		build 2>&1 | tee "$log"

	if grep -Eq 'NS(Camera|Microphone|PhotoLibrary|PhotoLibraryAdd)UsageDescription.*must be a non-empty string' "$log"; then
		printf 'Permissions iOS vides détectées dans le build Admin.\n' >&2
		exit 1
	fi

	local app="$derived/Build/Products/Debug-iphoneos/RicocheyAdmin.app"
	local binary="$app/RicocheyAdmin"
	test -x "$binary"
	test -f "$app/PrivacyInfo.xcprivacy"
	cmp -s "$output_root/PrivacyInfo.xcprivacy" "$app/PrivacyInfo.xcprivacy"
	/usr/bin/lipo "$binary" -verify_arch arm64
	[[ "$(/usr/libexec/PlistBuddy -c 'Print :CFBundleIdentifier' "$app/Info.plist")" == "com.m4d135.ricochey.admin" ]]
	/usr/bin/otool -L "$binary" > "$derived/linked-libraries.txt"
	/usr/bin/nm "$binary" > "$derived/exported-symbols.txt"
	if grep -Eq '/StoreKit\.framework/StoreKit|/GameKit\.framework/GameKit' "$derived/linked-libraries.txt"; then
		printf 'Le build iOS Admin local ne doit pas lier les capacités commerciales Apple.\n' >&2
		exit 1
	fi
	if grep -Eq 'register_godot_storekit2_types|register_gamecenter_types' "$derived/exported-symbols.txt"; then
		printf 'Un plugin commercial Apple a été lié dans le build iOS Admin local.\n' >&2
		exit 1
	fi
	printf 'StoreKit et Game Center restent réservés au build iOS public.\n'
	printf 'App iOS Admin Debug non signée validée : %s\n' "$app"
}

case "$TARGET" in
	macos) build_macos_admin ;;
	ios) build_ios_admin ;;
	all)
		build_macos_admin
		build_ios_admin
		;;
esac

printf '\n✅ Build natif Admin %s validé, local uniquement.\n' "$TARGET"
