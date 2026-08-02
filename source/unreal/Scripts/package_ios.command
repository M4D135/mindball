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

# Ces deux CVar read-only pilotent les permutations de vertex factories. Le
# cooker iOS tourne dans un processus Mac et doit donc les lire depuis la
# configuration commune, pas depuis un override IOS chargé seulement sur
# l'appareil. Une divergence fait crasher les matériaux moteur au démarrage.
if grep -Eq '^[[:space:]]*r\.(Mobile\.SupportGPUScene|InstancedStaticMeshes\.UseInstancedStaticMeshVertexFactory)=' \
  "$PROJECT_DIR/Config/IOS/IOSEngine.ini"; then
  print -u2 "CVar shader mobile interdite dans Config/IOS/IOSEngine.ini (divergence cook/runtime)."
  exit 3
fi
if ! grep -Fqx 'r.Mobile.SupportGPUScene=1' "$PROJECT_DIR/Config/DefaultEngine.ini" \
  || ! grep -Fqx 'r.InstancedStaticMeshes.UseInstancedStaticMeshVertexFactory=0' "$PROJECT_DIR/Config/DefaultEngine.ini"; then
  print -u2 "Les CVar GPU Scene/ISM VF communes attendues manquent dans DefaultEngine.ini."
  exit 3
fi

args=(
  BuildCookRun
  # AutomationTool est mono-instance. Si un autre jeu termine son cook iOS,
  # mettre Ricochey en file évite un faux échec et un relancement manuel.
  -WaitForUATMutex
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
# Xcode copie l'executable dans le bundle existant. Si un ancien bundle
# contient deja un dossier portant le nom de l'executable, le nouveau binaire
# est imbrique en Ricochey/Ricochey et codesign refuse l'app. Toujours repartir
# d'un bundle vide ; les builds physiques conserves sont archives dans backups/.
rm -rf -- "$PROJECT_DIR/Binaries/IOS/Ricochey.app"
find "$ARCHIVE_DIR" -maxdepth 1 -type d -name '*.app' -prune -exec rm -rf -- {} +
# Ne jamais reutiliser silencieusement l'IPA du build precedent lorsque
# UE/Xcode ne produit qu'une nouvelle .app.
find "$ARCHIVE_DIR" -maxdepth 1 -type f -name '*.ipa' -delete
"$UAT" "${args[@]}"

IPA="$(find "$ARCHIVE_DIR" -type f -name '*.ipa' -print -quit)"
if [[ -z "$IPA" ]]; then
  # Le workflow Xcode moderne d'UE 5.8 archive une .app iPhone signee mais ne
  # cree plus toujours le conteneur IPA en Development. Une IPA est simplement
  # cette app sous Payload/ ; conserver la signature interne intacte.
  APP="$(find "$ARCHIVE_DIR" -maxdepth 1 -type d -name '*.app' -print -quit)"
  if [[ -z "$APP" ]]; then
    print -u2 "Ni IPA ni app iOS dans $ARCHIVE_DIR. Verifier certificat, profil et Team Xcode."
    exit 1
  fi
  TMP_IPA="$(mktemp -d "${TMPDIR:-/tmp}/ricochey-ipa.XXXXXX")"
  mkdir -p "$TMP_IPA/Payload"
  ditto "$APP" "$TMP_IPA/Payload/${APP:t}"
  IPA="$ARCHIVE_DIR/Ricochey-${CONFIGURATION}.ipa"
  (
    cd "$TMP_IPA"
    /usr/bin/zip -qry "$IPA" Payload
  )
  find "$TMP_IPA" -depth -delete
fi
print "Archive iOS prete: $IPA"
