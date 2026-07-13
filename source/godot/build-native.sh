#!/bin/bash
# Exports reproductibles Ricochey depuis macOS.
#
# Usage :
#   ./build-native.sh all
#   ./build-native.sh ios --skip-tests
#   GODOT=/chemin/vers/Godot ./build-native.sh windows
#
# Les builds iOS sont compilés sans signature : la signature et l'envoi Store
# restent des étapes explicites dans Xcode/App Store Connect.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PACKAGES="$ROOT/build/packages"
TARGET="all"
SKIP_TESTS=false
GODOT="${GODOT:-}"

usage() {
	printf 'Usage: %s [all|linux|windows|macos|ios] [--skip-tests]\n' "$(basename "$0")"
}

for arg in "$@"; do
	case "$arg" in
		all|linux|windows|macos|ios) TARGET="$arg" ;;
		--skip-tests) SKIP_TESTS=true ;;
		-h|--help) usage; exit 0 ;;
		*) printf 'Argument inconnu: %s\n' "$arg" >&2; usage >&2; exit 2 ;;
	esac
done

if [[ -z "$GODOT" ]]; then
	for candidate in \
		"$HOME/bin/godot" \
		"$(command -v godot 2>/dev/null || true)" \
		"$(command -v godot4 2>/dev/null || true)" \
		"/Applications/Godot.app/Contents/MacOS/Godot"; do
		if [[ -n "$candidate" && -x "$candidate" ]]; then
			GODOT="$candidate"
			break
		fi
	done
fi

if [[ -z "$GODOT" || ! -x "$GODOT" ]]; then
	printf 'Godot introuvable. Définis GODOT=/chemin/vers/Godot.\n' >&2
	exit 2
fi

mkdir -p "$PACKAGES"
cd "$ROOT"

if [[ "$SKIP_TESTS" == false ]]; then
	./run-tests.sh
fi

export_release() {
	local preset="$1"
	local output="$2"
	mkdir -p "$(dirname "$output")"
	printf '\n==> Export %s\n' "$preset"
	"$GODOT" --headless --quiet --path "$ROOT" --export-release "$preset" "$output"
}

verify_public_artifact() {
	"$ROOT/verify-admin-artifact.sh" public "$1"
}

package_linux() {
	local staging
	staging="$(mktemp -d "${TMPDIR:-/tmp}/ricochey-linux.XXXXXX")"
	mkdir -p "$staging/Ricochey-linux-x86_64"
	cp "$ROOT/build/ricochey.x86_64" "$staging/Ricochey-linux-x86_64/Ricochey"
	chmod +x "$staging/Ricochey-linux-x86_64/Ricochey"
	printf 'Ricochey Linux x86_64\nLancer : ./Ricochey\n' > "$staging/Ricochey-linux-x86_64/README.txt"
	rm -f "$PACKAGES/Ricochey-linux-x86_64.zip"
	(
		cd "$staging/Ricochey-linux-x86_64"
		/usr/bin/zip -q -r "$PACKAGES/Ricochey-linux-x86_64.zip" .
	)
	rm -rf "$staging"
}

package_windows() {
	local staging
	staging="$(mktemp -d "${TMPDIR:-/tmp}/ricochey-windows.XXXXXX")"
	mkdir -p "$staging/Ricochey-windows-x86_64"
	cp "$ROOT/build/windows/Ricochey.exe" "$staging/Ricochey-windows-x86_64/Ricochey.exe"
	cp "$ROOT/build/windows/Ricochey.pck" "$staging/Ricochey-windows-x86_64/Ricochey.pck"
	printf 'Ricochey Windows x86_64\nLancer : Ricochey.exe\n' > "$staging/Ricochey-windows-x86_64/README.txt"
	rm -f "$PACKAGES/Ricochey-windows-x86_64.zip"
	(
		cd "$staging/Ricochey-windows-x86_64"
		/usr/bin/zip -q -r "$PACKAGES/Ricochey-windows-x86_64.zip" .
	)
	rm -rf "$staging"
}

build_linux() {
	export_release "Linux" "$ROOT/build/ricochey.x86_64"
	verify_public_artifact "$ROOT/build/ricochey.x86_64"
	/usr/bin/file "$ROOT/build/ricochey.x86_64" | grep -q 'ELF 64-bit'
	package_linux
}

build_windows() {
	export_release "Windows" "$ROOT/build/windows/Ricochey.exe"
	test -s "$ROOT/build/windows/Ricochey.pck"
	verify_public_artifact "$ROOT/build/windows/Ricochey.pck"
	/usr/bin/file "$ROOT/build/windows/Ricochey.exe" | grep -q 'PE32+'
	package_windows
}

build_macos() {
	export_release "macOS" "$ROOT/build-macos/Ricochey.app"
	local binary="$ROOT/build-macos/Ricochey.app/Contents/MacOS/Ricochey"
	local pck="$ROOT/build-macos/Ricochey.app/Contents/Resources/Ricochey.pck"
	test -x "$binary"
	test -s "$pck"
	verify_public_artifact "$pck"
	/usr/bin/lipo "$binary" -verify_arch x86_64 arm64
	rm -f "$PACKAGES/Ricochey-macOS-universal.zip"
	/usr/bin/ditto -c -k --sequesterRsrc --keepParent "$ROOT/build-macos/Ricochey.app" "$PACKAGES/Ricochey-macOS-universal.zip"
}

remove_unused_ios_permissions() {
	local plist="$ROOT/build-ios/Ricochey/Ricochey-Info.plist"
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
	local manifest="$ROOT/build-ios/PrivacyInfo.xcprivacy"
	test -f "$manifest"
	/usr/bin/plutil -lint "$manifest"
	[[ "$(/usr/bin/plutil -extract NSPrivacyTracking raw -o - "$manifest")" == "false" ]]
	if /usr/libexec/PlistBuddy -c 'Print :NSPrivacyCollectedDataTypes' "$manifest" >/dev/null 2>&1; then
		printf 'Le build sans collecte ne doit pas déclarer NSPrivacyCollectedDataTypes.\n' >&2
		exit 1
	fi
	if /usr/libexec/PlistBuddy -c 'Print :NSPrivacyTrackingDomains' "$manifest" >/dev/null 2>&1; then
		printf 'Le build sans tracking ne doit pas déclarer de domaine de tracking.\n' >&2
		exit 1
	fi
	for token in \
		NSPrivacyAccessedAPICategoryFileTimestamp DDA9.1 C617.1 \
		NSPrivacyAccessedAPICategorySystemBootTime 35F9.1 \
		NSPrivacyAccessedAPICategoryDiskSpace E174.1 85F4.1; do
		grep -q "$token" "$manifest"
	done
}

build_ios() {
	if [[ "$(uname -s)" != "Darwin" ]]; then
		printf 'La cible iOS requiert macOS et Xcode.\n' >&2
		exit 2
	fi
	export_release "iOS" "$ROOT/build-ios/Ricochey.xcodeproj"
	verify_public_artifact "$ROOT/build-ios/Ricochey.pck"
	remove_unused_ios_permissions
	validate_ios_privacy
	/usr/libexec/PlistBuddy -c 'Print :com.apple.developer.game-center' "$ROOT/build-ios/Ricochey/Ricochey.entitlements" | grep -q true

	local derived="$ROOT/build-ios/dd-release"
	local log="$ROOT/build-ios/xcode-release.log"
	local app="$derived/Build/Products/Release-iphoneos/Ricochey.app"
	rm -rf "$derived"
	printf '\n==> Compilation Xcode Release iOS arm64 (sans signature)\n'
	/usr/bin/xcodebuild -quiet \
		-project "$ROOT/build-ios/Ricochey.xcodeproj" \
		-scheme Ricochey \
		-configuration Release \
		-sdk iphoneos \
		-destination 'generic/platform=iOS' \
		-derivedDataPath "$derived" \
		CODE_SIGNING_ALLOWED=NO \
		CODE_SIGNING_REQUIRED=NO \
		build 2>&1 | tee "$log"

	if grep -Eq 'NS(Camera|Microphone|PhotoLibrary|PhotoLibraryAdd)UsageDescription.*must be a non-empty string' "$log"; then
		printf 'Permissions iOS vides détectées après post-traitement.\n' >&2
		exit 1
	fi
	test -x "$app/Ricochey"
	test -f "$app/PrivacyInfo.xcprivacy"
	cmp -s "$ROOT/build-ios/PrivacyInfo.xcprivacy" "$app/PrivacyInfo.xcprivacy"
	/usr/bin/lipo "$app/Ricochey" -verify_arch arm64
	/usr/bin/otool -L "$app/Ricochey" > "$derived/linked-libraries.txt"
	# Le linker Xcode peut localiser les symboles C++ des plugins statiques. `nm -gU`
	# les masquerait alors même que le code est présent et appelé par dummy.cpp.
	/usr/bin/nm "$app/Ricochey" > "$derived/exported-symbols.txt"
	grep -q '/StoreKit.framework/StoreKit' "$derived/linked-libraries.txt"
	grep -q '/GameKit.framework/GameKit' "$derived/linked-libraries.txt"
	grep -q '/usr/lib/swift/libswiftCore.dylib' "$derived/linked-libraries.txt"
	grep -q 'register_godot_storekit2_types' "$derived/exported-symbols.txt"
	grep -q 'register_gamecenter_types' "$derived/exported-symbols.txt"
	printf 'StoreKit 2, Game Center et runtime Swift liés dans le binaire iOS.\n'
	printf 'Projet Xcode et binaire iOS non signé validés : %s\n' "$app"
}

case "$TARGET" in
	linux) build_linux ;;
	windows) build_windows ;;
	macos) build_macos ;;
	ios) build_ios ;;
	all)
		build_linux
		build_windows
		build_macos
		build_ios
		;;
esac

archives=("$PACKAGES"/*.zip)
if [[ -e "${archives[0]}" ]]; then
	(
		cd "$PACKAGES"
		shasum -a 256 ./*.zip > SHA256SUMS
	)
fi

printf '\n✅ Build natif %s validé.\n' "$TARGET"
if [[ -f "$PACKAGES/SHA256SUMS" ]]; then
	printf 'Archives : %s\n' "$PACKAGES"
fi
