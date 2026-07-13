# QA iPhone/iPad physique — Ricochey

Ce workflow sépare quatre preuves qui étaient auparavant mélangées : compilation du code, signature Apple, communication avec l’appareil et recette humaine. Une compilation iOS non signée ne vaut pas installation ; une installation ne vaut pas validation tactile ou thermique.

## Préflight sans mutation

Depuis `source/godot` :

```bash
./ios-device-qa.sh preflight
```

La commande inspecte Xcode, le SDK iPhoneOS, l’identité Apple Development, le compte d’équipe connu de Xcode, le profil Ricochey, l’UDID autorisé, le mode développeur, les services DDI et le tunnel CoreDevice. Elle écrit un rapport local ignoré par Git dans `build-ios/device-qa/preflight.json` ; seuls les six derniers caractères de l’UDID y sont conservés.

Par défaut, le script :

- ne crée ni App ID ni profil ;
- n’enregistre aucun appareil dans le compte Apple ;
- ne compile, n’installe et ne lance rien ;
- ne contacte ni App Store Connect ni TestFlight.

Un préflight bloqué sort avec le code `3`. C’est un résultat de diagnostic, pas un échec du gameplay.

## État constaté le 13 juillet 2026

L’audit local a établi les points suivants sans prétendre à une validation physique :

- Xcode `26.6`, SDK iOS `26.5` ;
- iPhone 15 Pro Max appairé, iOS `27.0` bêta, mode développeur activé ;
- services DDI disponibles et tunnel CoreDevice connecté après interrogation détaillée de l’appareil ; la liste CoreDevice simple peut conserver un état périmé ;
- identité `Apple Development` valide dont le sujet de certificat porte `OU=GNXSSCX5F5` : c’est la Team ID réelle ; la valeur entre parenthèses dans le nom lisible du certificat n’est pas utilisée comme Team ID ;
- compte Apple du propriétaire connecté dans Xcode à la Personal Team `GNXSSCX5F5` ;
- profil `iOS Team Provisioning Profile: com.m4d135.ricochey.admin` créé pour la Personal Team, avec l’UDID de l’iPhone autorisé ;
- build Release public arm64 non signé vert ; build `RicocheyAdmin.app` signé Apple Development et installé sur l’iPhone ;
- développeur approuvé dans les Réglages iOS, lancement CoreDevice réussi et processus `RicocheyAdmin` confirmé actif ; aucune validation tactile ou thermique n’est encore revendiquée.

Apple répertorie Xcode 26.6 avec le SDK iOS 26.5. L’iPhone sous iOS 27 bêta apparaît néanmoins comme destination Xcode et CoreDevice expose un DDI fonctionnel ; le pipeline traite donc l’écart de version comme un avertissement tant que DDI et tunnel sont opérationnels. En cas de régression de connexion, utiliser un Xcode dont la colonne « Device Support » couvre l’OS installé : [Xcode — support officiel](https://developer.apple.com/support/xcode/).

## Provisionnement reproductible

1. Conserver le compte Apple du propriétaire connecté dans **Xcode → Settings → Apple Accounts** et vérifier la Personal Team `GNXSSCX5F5`.
2. Garder l’iPhone déverrouillé et joignable par câble ou réseau local ; le mode développeur, DDI et le tunnel sont déjà opérationnels sur l’appareil audité.
3. Autoriser explicitement Xcode à créer le profil, puis, si Xcode le demande, autoriser séparément l’inscription de l’appareil.
4. Relancer le préflight jusqu’à obtenir un profil Ricochey et l’UDID présent dans ce profil.

Apple limite le nombre d’appareils enregistrables par famille et par année. Le script ne déclenche donc jamais cette opération implicitement : [distribution aux appareils enregistrés](https://developer.apple.com/documentation/xcode/distributing-your-app-to-registered-devices).

## Build, inscription explicite et lancement

Pour créer ou rafraîchir le profil public :

```bash
./ios-device-qa.sh build --allow-provisioning-updates
```

Pour la variante locale avec `OPTIONS → ADMIN`, construire d’abord son projet puis utiliser le même pipeline avec `--admin` :

```bash
./build-native-admin.sh ios --skip-tests
./ios-device-qa.sh build --admin --allow-provisioning-updates
```

Si le portail ne connaît pas encore l’appareil, et seulement après avoir décidé d’utiliser un slot annuel :

```bash
./ios-device-qa.sh run \
  --admin \
  --allow-provisioning-updates \
  --allow-device-registration
```

`--allow-device-registration` est refusé sans `--allow-provisioning-updates`. Le build est Debug, local et signé Apple Development ; aucune archive de distribution n’est créée. La variante Admin utilise `RicocheyAdmin.app` et le bundle `com.m4d135.ricochey.admin`, distincts de l’app publique. Elle retire In-App Purchase et Game Center afin de rester provisionnable par la Personal Team ; le preset public conserve ces capacités pour le futur compte Apple Developer de distribution.

À la toute première installation Personal Team, approuver le certificat sur l’iPhone dans **Réglages → Général → VPN et gestion de l’appareil → App du développeur → Faire confiance**, puis relancer :

```bash
./ios-device-qa.sh launch --admin
```

Pour répéter un cadrage sur la vraie app Debug, sans bandeau PREVIEW et sans écrire un faux PNG local :

```bash
./ios-device-qa.sh launch --store-shot tunnel --layout portrait
```

Les scènes acceptées sont `title`, `tunnel`, `boost`, `daily`, `map`, `editor` et `accessibility`. La capture finale doit être faite avec la commande système de l’iPhone/iPad. Les arguments `--capture-rehearsal` et `--shot` restent réservés à la maquette locale et ne sont jamais transmis par ce pipeline.

## Session de recette avec preuves

Créer une session locale :

```bash
./ios-device-qa.sh new-session --scope iphone
```

Le dossier créé sous `build-ios/device-qa/sessions/` contient :

- `preflight.json`, photographie reproductible de l’environnement ;
- `matrix.tsv`, copie éditable de la matrice versionnée ;
- `evidence/`, captures, vidéos, exports Instruments ou journaux associés à chaque ligne ;
- `logs/`, journaux complémentaires.

Pour chaque cas, remplacer `TODO` par `PASS`, `FAIL` ou `BLOCKED`, puis remplacer `PENDING` dans la colonne `evidence`. Une ligne `PASS` doit référencer un fichier relatif réellement présent, par exemple `evidence/IPH-003.png`.

Valider seulement l’iPhone, puis la recette finale :

```bash
./ios-device-qa.sh validate-session --session build-ios/device-qa/sessions/SESSION --scope iphone
./ios-device-qa.sh validate-session --session build-ios/device-qa/sessions/SESSION --scope all
```

Le scope `all` exige les lignes iPhone, iPad, sandbox StoreKit/Game Center et les dix captures système. Un `TODO`, `FAIL`, `BLOCKED`, une preuve vide ou un chemin absent interdit le verdict final.

## Mesure humaine minimale

- Quinze minutes de jeu continu en profil FLUIDE, puis mémoire, batterie, température ressentie et éventuels hangs.
- Portrait, paysage, dix rotations, pause et reprise pendant le mouvement.
- Mode tactile **NORMAL** sélectionné par défaut (1 doigt vise, 2 avancent, 3 boostent) et mode **1 DOIGT** sans avance automatique, avec boost, Atelier, Pause et Quit.
- Stages contenant petits triangles, ouvertures mobiles et passages bas ; toute collision impassable est P0.
- Mode silencieux, écouteurs, interruption audio, haptique activée/désactivée.
- Force-quit en run, reprise exacte, absence de double récompense.
- Build public : aucun admin ; build Release : arguments de capture refusés.

Le simulateur et les répétitions Web restent utiles pour le cadrage, mais Apple rappelle qu’ils ne reproduisent pas toutes les caractéristiques ni les performances d’un appareil physique : [Running your app on simulated or physical devices](https://developer.apple.com/documentation/xcode/running-your-app-on-simulated-or-physical-devices).
