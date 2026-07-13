#!/usr/bin/env bash
# Préflight, build signé, installation et journal de recette iOS physique.
# Les mutations du compte Apple et l'enregistrement d'appareil restent opt-in.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT="$ROOT/build-ios/Ricochey.xcodeproj"
SCHEME="Ricochey"
TEAM_ID="GNXSSCX5F5"
BUNDLE_ID="com.m4d135.ricochey"
APP_NAME="Ricochey"
VARIANT="public"
EXPORT_HINT="./build-native.sh ios --skip-tests"
MATRIX_TEMPLATE="$ROOT/qa/ios_device_matrix.tsv"
OUTPUT_ROOT="$ROOT/build-ios/device-qa"
ACTION="preflight"
DEVICE_SELECTOR=""
SESSION_DIR=""
SCOPE="all"
JSON_OUTPUT=""
STORE_SHOT=""
LAYOUT=""
ALLOW_PROVISIONING=false
ALLOW_REGISTRATION=false
ADMIN_BUILD=false
REQUIRE_GAME_CENTER=true

usage() {
	cat <<'USAGE'
Usage : ./ios-device-qa.sh ACTION [options]

Actions :
  preflight        Audite Xcode, signature, profil et appareil sans mutation (défaut).
  build            Compile une app Debug signée dans build-ios/device-qa/.
  install          Installe la dernière app signée sur l'appareil sélectionné.
  launch           Lance l'app installée et conserve les journaux devicectl.
  run              Enchaîne build, install et launch.
  new-session      Crée une matrice de recette et un rapport de préflight locaux.
  validate-session Refuse une recette incomplète ou dépourvue de preuves.

Options :
  --device ID|NOM                 Sélectionne un UDID, identifiant CoreDevice ou nom unique.
  --json-output FICHIER           Chemin du rapport JSON de préflight.
  --session DOSSIER               Session à créer ou valider.
  --scope iphone|ipad|sandbox|capture|all
  --store-shot SCENE              title|tunnel|boost|daily|map|editor|accessibility.
  --layout portrait|wide          Cadrage Debug pour une future capture système.
  --admin                         Utilise le projet et le bundle iOS Admin Debug.
  --allow-provisioning-updates    Autorise Xcode à créer/télécharger un profil.
  --allow-device-registration     Autorise explicitement l'inscription de l'appareil.

Par défaut, aucune écriture n'est faite dans le compte Apple, aucune app n'est
installée et aucun processus n'est lancé sur l'iPhone/iPad.
USAGE
}

die() {
	printf 'ERREUR : %s\n' "$*" >&2
	exit 2
}

if [[ $# -gt 0 && "$1" != -* ]]; then
	ACTION="$1"
	shift
fi

while [[ $# -gt 0 ]]; do
	case "$1" in
		--device)
			[[ $# -ge 2 ]] || die "--device exige une valeur"
			DEVICE_SELECTOR="$2"
			shift 2
			;;
		--json-output)
			[[ $# -ge 2 ]] || die "--json-output exige un chemin"
			JSON_OUTPUT="$2"
			shift 2
			;;
		--session)
			[[ $# -ge 2 ]] || die "--session exige un dossier"
			SESSION_DIR="$2"
			shift 2
			;;
		--scope)
			[[ $# -ge 2 ]] || die "--scope exige une valeur"
			SCOPE="$2"
			shift 2
			;;
		--store-shot)
			[[ $# -ge 2 ]] || die "--store-shot exige une scène"
			STORE_SHOT="$2"
			shift 2
			;;
		--layout)
			[[ $# -ge 2 ]] || die "--layout exige portrait ou wide"
			LAYOUT="$2"
			shift 2
			;;
		--admin)
			ADMIN_BUILD=true
			shift
			;;
		--allow-provisioning-updates)
			ALLOW_PROVISIONING=true
			shift
			;;
		--allow-device-registration)
			ALLOW_REGISTRATION=true
			shift
			;;
		-h|--help)
			usage
			exit 0
			;;
		*)
			die "argument inconnu : $1"
			;;
	esac
done

case "$ACTION" in
	preflight|build|install|launch|run|new-session|validate-session) ;;
	*) usage >&2; die "action inconnue : $ACTION" ;;
esac
case "$SCOPE" in
	iphone|ipad|sandbox|capture|all) ;;
	*) die "scope invalide : $SCOPE" ;;
esac
if [[ -n "$STORE_SHOT" ]]; then
	case "$STORE_SHOT" in
		title|tunnel|boost|daily|map|editor|accessibility) ;;
		*) die "scène de capture inconnue : $STORE_SHOT" ;;
	esac
fi
if [[ -n "$LAYOUT" && "$LAYOUT" != "portrait" && "$LAYOUT" != "wide" ]]; then
	die "--layout accepte seulement portrait ou wide"
fi
if [[ "$ALLOW_REGISTRATION" == true && "$ALLOW_PROVISIONING" != true ]]; then
	die "--allow-device-registration exige aussi --allow-provisioning-updates"
fi

if [[ "$ADMIN_BUILD" == true ]]; then
	PROJECT="$ROOT/build-ios-admin/RicocheyAdmin.xcodeproj"
	SCHEME="RicocheyAdmin"
	BUNDLE_ID="com.m4d135.ricochey.admin"
	APP_NAME="RicocheyAdmin"
	VARIANT="admin"
	EXPORT_HINT="./build-native-admin.sh ios --skip-tests"
	OUTPUT_ROOT="$ROOT/build-ios-admin/device-qa"
	REQUIRE_GAME_CENTER=false
fi

for command in xcodebuild xcrun security codesign jq plutil openssl; do
	command -v "$command" >/dev/null 2>&1 || die "commande requise absente : $command"
done
[[ "$(uname -s)" == "Darwin" ]] || die "la QA iOS physique exige macOS"

TMP_WORK="$(mktemp -d "${TMPDIR:-/tmp}/ricochey-ios-qa.XXXXXX")"
trap 'rm -rf "$TMP_WORK"' EXIT

XCODE_VERSION=""
SDK_VERSION=""
IDENTITY_OK=false
ACCOUNT_OK=false
PROFILE_OK=false
PROFILE_DEVICE_OK=false
PROFILE_GAME_CENTER=false
PROFILE_NAME=""
PROFILE_PATH=""
DEVICE_KNOWN=false
DEVICE_NAME=""
DEVICE_MODEL=""
DEVICE_UDID=""
DEVICE_OS=""
DEVICE_BUILD=""
DEVICE_RELEASE=""
DEVICE_MODE="unknown"
DEVICE_DDI=false
DEVICE_TUNNEL="unknown"
SDK_MISMATCH=false
READY_SIGNED_BUILD=false
READY_INSTALL=false
BLOCKERS=()
WARNINGS=()

collect_toolchain() {
	XCODE_VERSION="$(xcodebuild -version | sed -n '1s/^Xcode //p')"
	SDK_VERSION="$(xcrun --sdk iphoneos --show-sdk-version 2>/dev/null || true)"
	[[ -n "$XCODE_VERSION" && -n "$SDK_VERSION" ]] || die "toolchain iOS Xcode incomplète"
}

collect_device() {
	local devices_json="$TMP_WORK/devices.json"
	if ! xcrun devicectl list devices --json-output "$devices_json" >/dev/null 2>&1; then
		WARNINGS+=("CoreDevice n'a pas pu énumérer les appareils")
		return
	fi
	local selected count selected_id details_json detailed
	if [[ -n "$DEVICE_SELECTOR" ]]; then
		count="$(jq --arg wanted "$DEVICE_SELECTOR" '[.result.devices[] | select(.hardwareProperties.platform == "iOS" and .hardwareProperties.reality == "physical") | select(.identifier == $wanted or .hardwareProperties.udid == $wanted or .deviceProperties.name == $wanted)] | length' "$devices_json")"
		[[ "$count" == "1" ]] || die "--device doit désigner exactement un appareil physique iOS (trouvé : $count)"
		selected="$(jq -c --arg wanted "$DEVICE_SELECTOR" '[.result.devices[] | select(.hardwareProperties.platform == "iOS" and .hardwareProperties.reality == "physical") | select(.identifier == $wanted or .hardwareProperties.udid == $wanted or .deviceProperties.name == $wanted)][0]' "$devices_json")"
	else
		count="$(jq '[.result.devices[] | select(.hardwareProperties.platform == "iOS" and .hardwareProperties.reality == "physical")] | length' "$devices_json")"
		[[ "$count" != "0" ]] || return
		selected="$(jq -c '[.result.devices[] | select(.hardwareProperties.platform == "iOS" and .hardwareProperties.reality == "physical")] | sort_by(.connectionProperties.lastConnectionDate // "") | last' "$devices_json")"
	fi
	# `list devices` peut conserver un état DDI/tunnel périmé. La commande de
	# détail réveille CoreDevice et fournit l'état réellement utilisable.
	selected_id="$(jq -r '.identifier // empty' <<<"$selected")"
	details_json="$TMP_WORK/device-details.json"
	if [[ -n "$selected_id" ]] && xcrun devicectl device info details --device "$selected_id" --json-output "$details_json" >/dev/null 2>&1; then
		detailed="$(jq -c '.result // empty' "$details_json")"
		[[ -z "$detailed" ]] || selected="$detailed"
	fi
	DEVICE_KNOWN=true
	DEVICE_NAME="$(jq -r '.deviceProperties.name // "inconnu"' <<<"$selected")"
	DEVICE_MODEL="$(jq -r '.hardwareProperties.marketingName // .hardwareProperties.productType // "inconnu"' <<<"$selected")"
	DEVICE_UDID="$(jq -r '.hardwareProperties.udid // ""' <<<"$selected")"
	DEVICE_OS="$(jq -r '.deviceProperties.osVersionNumber // "inconnu"' <<<"$selected")"
	DEVICE_BUILD="$(jq -r '.deviceProperties.osBuildUpdate // "inconnu"' <<<"$selected")"
	DEVICE_RELEASE="$(jq -r '.deviceProperties.releaseType // "inconnu"' <<<"$selected")"
	DEVICE_MODE="$(jq -r '.deviceProperties.developerModeStatus // "unknown"' <<<"$selected")"
	DEVICE_DDI="$(jq -r '.deviceProperties.ddiServicesAvailable // false' <<<"$selected")"
	DEVICE_TUNNEL="$(jq -r '.connectionProperties.tunnelState // "unknown"' <<<"$selected")"
}

collect_signing() {
	local identity_line cert_name cert_path subject cert_team
	while IFS= read -r identity_line; do
		cert_name="$(sed -nE 's/.*"([^"]+)".*/\1/p' <<<"$identity_line")"
		[[ -n "$cert_name" ]] || continue
		cert_path="$TMP_WORK/signing-certificate.pem"
		security find-certificate -c "$cert_name" -p > "$cert_path" 2>/dev/null || continue
		subject="$(openssl x509 -in "$cert_path" -noout -subject -nameopt RFC2253 2>/dev/null || true)"
		cert_team="$(sed -nE 's/.*OU=([^,]+).*/\1/p' <<<"$subject")"
		if [[ "$cert_team" == "$TEAM_ID" ]]; then
			IDENTITY_OK=true
			break
		fi
	done < <(security find-identity -v -p codesigning 2>/dev/null | grep 'Apple Development:' || true)
	local prefs="$HOME/Library/Preferences/com.apple.dt.Xcode.plist"
	if [[ -f "$prefs" ]] && plutil -p "$prefs" 2>/dev/null | grep -Fq "$TEAM_ID"; then
		ACCOUNT_OK=true
	fi
	local profile decoded team app_identifier game_center expiration expiration_epoch now_epoch index=0
	for profile in \
		"$HOME/Library/Developer/Xcode/UserData/Provisioning Profiles"/*.mobileprovision \
		"$HOME/Library/MobileDevice/Provisioning Profiles"/*.mobileprovision; do
		[[ -f "$profile" ]] || continue
		index=$((index + 1))
		decoded="$TMP_WORK/profile-$index.plist"
		security cms -D -i "$profile" -o "$decoded" >/dev/null 2>&1 || continue
		team="$(/usr/libexec/PlistBuddy -c 'Print :TeamIdentifier:0' "$decoded" 2>/dev/null || true)"
		app_identifier="$(/usr/libexec/PlistBuddy -c 'Print :Entitlements:application-identifier' "$decoded" 2>/dev/null || true)"
		[[ "$team" == "$TEAM_ID" && ( "$app_identifier" == "$TEAM_ID.$BUNDLE_ID" || "$app_identifier" == "$TEAM_ID.*" ) ]] || continue
		expiration="$(/usr/libexec/PlistBuddy -c 'Print :ExpirationDate' "$decoded" 2>/dev/null || true)"
		expiration_epoch="$(LC_ALL=C date -j -f '%a %b %d %T %Z %Y' "$expiration" '+%s' 2>/dev/null || true)"
		now_epoch="$(date '+%s')"
		if [[ -n "$expiration_epoch" && "$expiration_epoch" -le "$now_epoch" ]]; then
			WARNINGS+=("Un profil Ricochey local est expiré")
			continue
		fi
		PROFILE_OK=true
		PROFILE_PATH="$profile"
		PROFILE_NAME="$(/usr/libexec/PlistBuddy -c 'Print :Name' "$decoded" 2>/dev/null || basename "$profile")"
		game_center="$(/usr/libexec/PlistBuddy -c 'Print :Entitlements:com.apple.developer.game-center' "$decoded" 2>/dev/null || true)"
		[[ "$game_center" == "true" ]] && PROFILE_GAME_CENTER=true
		if [[ -n "$DEVICE_UDID" ]] && /usr/libexec/PlistBuddy -c 'Print :ProvisionedDevices' "$decoded" 2>/dev/null | grep -Fq "$DEVICE_UDID"; then
			PROFILE_DEVICE_OK=true
		fi
		break
	done
}

collect_readiness() {
	BLOCKERS=()
	[[ "$IDENTITY_OK" == true ]] || BLOCKERS+=("Identité Apple Development absente pour l'équipe $TEAM_ID")
	if [[ "$PROFILE_OK" != true ]]; then
		BLOCKERS+=("Profil iOS Development Ricochey absent")
		[[ "$ACCOUNT_OK" == true ]] || BLOCKERS+=("Compte Xcode de l'équipe $TEAM_ID non connecté")
	elif [[ "$REQUIRE_GAME_CENTER" == true && "$PROFILE_GAME_CENTER" != true ]]; then
		BLOCKERS+=("Le profil Ricochey local ne porte pas l'entitlement Game Center")
	fi
	if [[ "$DEVICE_KNOWN" != true ]]; then
		BLOCKERS+=("Aucun iPhone/iPad physique connu de CoreDevice")
	else
		[[ "$DEVICE_MODE" == "enabled" ]] || BLOCKERS+=("Mode développeur désactivé sur l'appareil")
		[[ "$DEVICE_DDI" == true ]] || BLOCKERS+=("Services DDI indisponibles pour cet OS")
		if [[ "$DEVICE_TUNNEL" == "unavailable" || "$DEVICE_TUNNEL" == "disconnected" || "$DEVICE_TUNNEL" == "unknown" ]]; then
			BLOCKERS+=("Connexion CoreDevice non opérationnelle ($DEVICE_TUNNEL)")
		fi
		local sdk_major="${SDK_VERSION%%.*}" device_major="${DEVICE_OS%%.*}"
		if [[ "$sdk_major" =~ ^[0-9]+$ && "$device_major" =~ ^[0-9]+$ && "$device_major" -gt "$sdk_major" ]]; then
			SDK_MISMATCH=true
			WARNINGS+=("OS appareil $DEVICE_OS plus récent que le SDK iOS $SDK_VERSION ; DDI/CoreDevice décide de la compatibilité réelle")
		fi
		[[ "$PROFILE_DEVICE_OK" == true ]] || BLOCKERS+=("Appareil absent du profil de développement Ricochey")
	fi
	if [[ "$IDENTITY_OK" == true && "$PROFILE_OK" == true && ( "$REQUIRE_GAME_CENTER" != true || "$PROFILE_GAME_CENTER" == true ) ]]; then
		READY_SIGNED_BUILD=true
	fi
	if [[ "$READY_SIGNED_BUILD" == true && "$DEVICE_KNOWN" == true && "$PROFILE_DEVICE_OK" == true && "$DEVICE_MODE" == "enabled" && "$DEVICE_DDI" == true && "$DEVICE_TUNNEL" != "unavailable" && "$DEVICE_TUNNEL" != "disconnected" && "$DEVICE_TUNNEL" != "unknown" ]]; then
		READY_INSTALL=true
	fi
}

collect_all() {
	collect_toolchain
	collect_device
	collect_signing
	collect_readiness
}

bool_word() {
	[[ "$1" == true ]] && printf 'PASS' || printf 'BLOCKED'
}

write_preflight_json() {
	local destination="$1"
	local blockers_json warnings_json generated profile_file udid_suffix
	if [[ ${#BLOCKERS[@]} -gt 0 ]]; then
		blockers_json="$(jq -cn --args '$ARGS.positional' "${BLOCKERS[@]}")"
	else
		blockers_json='[]'
	fi
	if [[ ${#WARNINGS[@]} -gt 0 ]]; then
		warnings_json="$(jq -cn --args '$ARGS.positional' "${WARNINGS[@]}")"
	else
		warnings_json='[]'
	fi
	generated="$(date -u '+%Y-%m-%dT%H:%M:%SZ')"
	profile_file="$(basename "$PROFILE_PATH" 2>/dev/null || true)"
	udid_suffix="${DEVICE_UDID: -6}"
	mkdir -p "$(dirname "$destination")"
	jq -n \
		--arg generated_at "$generated" \
		--arg xcode "$XCODE_VERSION" \
		--arg sdk "$SDK_VERSION" \
		--arg team "$TEAM_ID" \
		--arg bundle "$BUNDLE_ID" \
		--arg variant "$VARIANT" \
		--arg profile_name "$PROFILE_NAME" \
		--arg profile_file "$profile_file" \
		--arg device_name "$DEVICE_NAME" \
		--arg device_model "$DEVICE_MODEL" \
		--arg device_udid_suffix "$udid_suffix" \
		--arg device_os "$DEVICE_OS" \
		--arg device_build "$DEVICE_BUILD" \
		--arg device_release "$DEVICE_RELEASE" \
		--arg developer_mode "$DEVICE_MODE" \
		--arg tunnel "$DEVICE_TUNNEL" \
		--argjson identity "$IDENTITY_OK" \
		--argjson account "$ACCOUNT_OK" \
		--argjson profile "$PROFILE_OK" \
		--argjson profile_game_center "$PROFILE_GAME_CENTER" \
		--argjson profile_device "$PROFILE_DEVICE_OK" \
		--argjson device_known "$DEVICE_KNOWN" \
		--argjson ddi "$DEVICE_DDI" \
		--argjson sdk_mismatch "$SDK_MISMATCH" \
		--argjson ready_build "$READY_SIGNED_BUILD" \
		--argjson ready_install "$READY_INSTALL" \
		--argjson blockers "$blockers_json" \
		--argjson warnings "$warnings_json" \
		'{schema: 1, generated_at: $generated_at, project: {variant: $variant, team_id: $team, bundle_id: $bundle}, toolchain: {xcode: $xcode, iphoneos_sdk: $sdk}, signing: {identity: $identity, xcode_account: $account, profile: $profile, profile_name: $profile_name, profile_file: $profile_file, game_center: $profile_game_center, selected_device_in_profile: $profile_device}, device: {known: $device_known, name: $device_name, model: $device_model, udid_suffix: $device_udid_suffix, os: $device_os, build: $device_build, release_type: $device_release, developer_mode: $developer_mode, ddi_services: $ddi, tunnel: $tunnel, sdk_mismatch: $sdk_mismatch}, readiness: {signed_build: $ready_build, install_and_launch: $ready_install}, blockers: $blockers, warnings: $warnings}' \
		> "$destination"
}

print_preflight() {
	printf '\nRicochey · préflight iOS physique · %s\n' "$VARIANT"
	printf '  Toolchain        %s  Xcode %s · SDK iOS %s\n' "$(bool_word true)" "$XCODE_VERSION" "$SDK_VERSION"
	printf '  Identité         %s  équipe %s\n' "$(bool_word "$IDENTITY_OK")" "$TEAM_ID"
	printf '  Compte Xcode     %s  équipe connectée\n' "$(bool_word "$ACCOUNT_OK")"
	printf '  Profil Ricochey  %s  %s\n' "$(bool_word "$PROFILE_OK")" "${PROFILE_NAME:-absent}"
	if [[ "$DEVICE_KNOWN" == true ]]; then
		printf '  Appareil         PASS  %s · %s · iOS %s %s\n' "$DEVICE_NAME" "$DEVICE_MODEL" "$DEVICE_OS" "$DEVICE_RELEASE"
		printf '  Mode développeur %s  %s\n' "$(bool_word "$([[ "$DEVICE_MODE" == "enabled" ]] && echo true || echo false)")" "$DEVICE_MODE"
		printf '  Services DDI     %s\n' "$(bool_word "$DEVICE_DDI")"
		printf '  Tunnel appareil  %s  %s\n' "$(bool_word "$([[ "$DEVICE_TUNNEL" != "unavailable" && "$DEVICE_TUNNEL" != "disconnected" && "$DEVICE_TUNNEL" != "unknown" ]] && echo true || echo false)")" "$DEVICE_TUNNEL"
	else
		printf '  Appareil         BLOCKED  aucun appareil physique sélectionnable\n'
	fi
	if [[ ${#BLOCKERS[@]} -gt 0 ]]; then
		printf '\nBlocages :\n'
		local item
		for item in "${BLOCKERS[@]}"; do printf '  - %s\n' "$item"; done
	fi
}

preflight() {
	collect_all
	local destination="${JSON_OUTPUT:-$OUTPUT_ROOT/preflight.json}"
	write_preflight_json "$destination" || return 2
	print_preflight
	printf '\nRapport : %s\n' "$destination"
	[[ ${#BLOCKERS[@]} -eq 0 ]] || return 3
}

require_runtime_device() {
	[[ "$DEVICE_KNOWN" == true ]] || die "aucun appareil physique sélectionné"
	[[ "$DEVICE_MODE" == "enabled" ]] || die "mode développeur non activé"
	[[ "$DEVICE_DDI" == true ]] || die "services DDI indisponibles ; utiliser un Xcode compatible avec iOS $DEVICE_OS"
	[[ "$DEVICE_TUNNEL" != "unavailable" && "$DEVICE_TUNNEL" != "disconnected" && "$DEVICE_TUNNEL" != "unknown" ]] || die "connexion appareil non opérationnelle ($DEVICE_TUNNEL)"
}

build_signed() {
	collect_all
	[[ -d "$PROJECT" ]] || die "projet Xcode absent ; lancer d'abord $EXPORT_HINT"
	[[ "$IDENTITY_OK" == true ]] || die "identité Apple Development absente pour $TEAM_ID"
	if [[ "$PROFILE_OK" != true ]]; then
		[[ "$ALLOW_PROVISIONING" == true ]] || die "profil Ricochey absent ; reconnecter le compte Xcode puis relancer avec --allow-provisioning-updates"
		[[ "$ACCOUNT_OK" == true ]] || die "aucun compte Xcode connecté pour l'équipe $TEAM_ID"
	fi
	local destination='generic/platform=iOS'
	# Bash 3.2 (encore livré par macOS) traite parfois l'expansion d'un tableau vide
	# comme une variable non définie sous `set -u`. Le tableau Xcode reste toujours
	# non vide grâce à -quiet, même sans option de provisioning.
	local xcode_args=("-quiet")
	if [[ "$ALLOW_PROVISIONING" == true ]]; then
		xcode_args+=("-allowProvisioningUpdates")
	fi
	if [[ "$ALLOW_REGISTRATION" == true ]]; then
		require_runtime_device
		destination="platform=iOS,id=$DEVICE_UDID"
		xcode_args+=("-allowProvisioningDeviceRegistration")
	fi
	local derived="$OUTPUT_ROOT/DerivedData"
	local log="$OUTPUT_ROOT/xcode-debug.log"
	local app="$derived/Build/Products/Debug-iphoneos/$APP_NAME.app"
	mkdir -p "$OUTPUT_ROOT"
	rm -rf "$derived"
	printf '\nCompilation signée Debug · destination %s\n' "$destination"
	xcode_args+=(
		-project "$PROJECT"
		-scheme "$SCHEME"
		-configuration Debug
		-sdk iphoneos
		-destination "$destination"
		-derivedDataPath "$derived"
		build
	)
	set +e
	xcodebuild "${xcode_args[@]}" 2>&1 | tee "$log"
	local build_status=${PIPESTATUS[0]}
	set -e
	[[ $build_status -eq 0 ]] || die "build Xcode signé en échec (voir $log)"
	[[ -d "$app" && -x "$app/$APP_NAME" ]] || die "app Debug absente après build"
	[[ "$(/usr/libexec/PlistBuddy -c 'Print :CFBundleIdentifier' "$app/Info.plist")" == "$BUNDLE_ID" ]] || die "bundle inattendu dans l'app Debug"
	codesign --verify --deep --strict "$app"
	[[ -f "$app/embedded.mobileprovision" ]] || die "profil embarqué absent"
	printf 'BUILD-SIGNED OK : %s\n' "$app"
}

embedded_profile_has_device() {
	local app="$1" decoded="$TMP_WORK/embedded.plist"
	security cms -D -i "$app/embedded.mobileprovision" -o "$decoded" >/dev/null 2>&1 || return 1
	/usr/libexec/PlistBuddy -c 'Print :ProvisionedDevices' "$decoded" 2>/dev/null | grep -Fq "$DEVICE_UDID"
}

install_app() {
	collect_all
	require_runtime_device
	local app="$OUTPUT_ROOT/DerivedData/Build/Products/Debug-iphoneos/$APP_NAME.app"
	[[ -d "$app" ]] || die "app signée absente ; lancer l'action build"
	codesign --verify --deep --strict "$app" || die "signature de l'app invalide"
	embedded_profile_has_device "$app" || die "le profil embarqué n'autorise pas l'appareil sélectionné"
	mkdir -p "$OUTPUT_ROOT"
	xcrun devicectl device install app \
		--device "$DEVICE_UDID" \
		--json-output "$OUTPUT_ROOT/install.json" \
		--log-output "$OUTPUT_ROOT/install.log" \
		"$app"
	printf 'INSTALL-DEVICE OK : %s · %s\n' "$DEVICE_NAME" "$DEVICE_MODEL"
}

launch_app() {
	collect_all
	require_runtime_device
	local launch_args=()
	if [[ -n "$STORE_SHOT" ]]; then
		launch_args+=("--store-capture" "--store-shot=$STORE_SHOT")
	fi
	if [[ "$LAYOUT" == "portrait" ]]; then
		launch_args+=("--portrait")
	elif [[ "$LAYOUT" == "wide" ]]; then
		launch_args+=("--wide")
	fi
	mkdir -p "$OUTPUT_ROOT"
	if [[ -n "$STORE_SHOT" || -n "$LAYOUT" ]]; then
		xcrun devicectl device process launch \
			--device "$DEVICE_UDID" \
			--terminate-existing \
			--json-output "$OUTPUT_ROOT/launch.json" \
			--log-output "$OUTPUT_ROOT/launch.log" \
			"$BUNDLE_ID" "${launch_args[@]}"
	else
		xcrun devicectl device process launch \
			--device "$DEVICE_UDID" \
			--terminate-existing \
			--json-output "$OUTPUT_ROOT/launch.json" \
			--log-output "$OUTPUT_ROOT/launch.log" \
			"$BUNDLE_ID"
	fi
	printf 'LAUNCH-DEVICE OK : %s%s\n' "$BUNDLE_ID" "${STORE_SHOT:+ · scène $STORE_SHOT}"
}

new_session() {
	[[ -f "$MATRIX_TEMPLATE" ]] || die "matrice QA absente : $MATRIX_TEMPLATE"
	if [[ -z "$SESSION_DIR" ]]; then
		SESSION_DIR="$OUTPUT_ROOT/sessions/$(date -u '+%Y%m%dT%H%M%SZ')"
	fi
	[[ ! -e "$SESSION_DIR" ]] || die "la session existe déjà : $SESSION_DIR"
	mkdir -p "$SESSION_DIR/evidence" "$SESSION_DIR/logs"
	cp "$MATRIX_TEMPLATE" "$SESSION_DIR/matrix.tsv"
	collect_all
	write_preflight_json "$SESSION_DIR/preflight.json" || die "rapport de préflight impossible à écrire"
	print_preflight
	printf '\nSESSION-QA créée : %s\n' "$SESSION_DIR"
	printf 'Éditer matrix.tsv, déposer chaque preuve sous evidence/, puis lancer :\n'
	printf '  ./ios-device-qa.sh validate-session --session %q --scope %s\n' "$SESSION_DIR" "$SCOPE"
}

validate_session() {
	[[ -n "$SESSION_DIR" ]] || die "--session est obligatoire pour validate-session"
	local matrix="$SESSION_DIR/matrix.tsv"
	[[ -f "$matrix" ]] || die "matrice de session absente : $matrix"
	local expected_header=$'id\tscope\tpriority\tarea\tscenario\texpected\tstatus\tevidence\tnotes'
	local actual_header
	IFS= read -r actual_header < "$matrix"
	[[ "$actual_header" == "$expected_header" ]] || die "en-tête de matrice invalide"
	local id row_scope priority area scenario expected status evidence notes
	local total=0 passed=0 failed=0
	while IFS=$'\034' read -r id row_scope priority area scenario expected status evidence notes; do
		[[ -n "$id" && "$id" != "id" ]] || continue
		if [[ "$SCOPE" != "all" && "$row_scope" != "$SCOPE" ]]; then
			continue
		fi
		total=$((total + 1))
		case "$status" in TODO|PASS|FAIL|BLOCKED) ;; *) printf 'STATUT INVALIDE %s : %s\n' "$id" "$status" >&2; failed=$((failed + 1)); continue ;; esac
		if [[ "$status" != "PASS" ]]; then
			printf 'NON VALIDÉ %s [%s] : %s\n' "$id" "$status" "$scenario" >&2
			failed=$((failed + 1))
			continue
		fi
		if [[ -z "$evidence" || "$evidence" == /* || "$evidence" == *..* || ! -e "$SESSION_DIR/$evidence" ]]; then
			printf 'PREUVE ABSENTE %s : %s\n' "$id" "${evidence:-<vide>}" >&2
			failed=$((failed + 1))
			continue
		fi
		passed=$((passed + 1))
	done < <(awk -F '\t' 'BEGIN { OFS=sprintf("%c", 28) } NR > 1 { print $1,$2,$3,$4,$5,$6,$7,$8,$9 }' "$matrix")
	[[ $total -gt 0 ]] || die "aucune ligne pour le scope $SCOPE"
	printf 'MATRICE %s : %d/%d PASS avec preuve\n' "$SCOPE" "$passed" "$total"
	[[ $failed -eq 0 && $passed -eq $total ]] || exit 1
	printf 'DEVICE-QA COMPLETE : %s\n' "$SESSION_DIR"
}

case "$ACTION" in
	preflight)
		preflight
		;;
	build)
		build_signed
		;;
	install)
		install_app
		;;
	launch)
		launch_app
		;;
	run)
		build_signed
		install_app
		launch_app
		;;
	new-session)
		new_session
		;;
	validate-session)
		validate_session
		;;
esac
