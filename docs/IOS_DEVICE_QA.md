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

## État constaté le 11 juillet 2026

L’audit local a établi les points suivants sans prétendre à une validation physique :

- Xcode `26.6`, SDK iOS `26.5` ;
- iPhone 15 Pro Max appairé, iOS `27.0` bêta, mode développeur activé ;
- services DDI indisponibles et tunnel CoreDevice déconnecté ;
- identité `Apple Development` valide pour l’équipe `6HJRVKZU33` ;
- aucun compte Xcode connecté pour cette équipe ;
- aucun profil de développement local pour `com.m4d135.ricochey` ; le seul profil local trouvé concernait une autre équipe et une autre app ;
- build Release arm64 non signé déjà vert, mais **aucune build Ricochey signée, installée ou lancée sur cet iPhone**.

Apple répertorie Xcode 26.6 avec le SDK iOS 26.5, tandis que la branche Xcode 27 fournit le SDK et le support d’appareil iOS 27. Utiliser un Xcode dont la colonne « Device Support » couvre l’OS réellement installé : [Xcode — support officiel](https://developer.apple.com/support/xcode/).

## Lever les deux blocages Apple

1. Installer ou sélectionner Xcode 27 bêta 3 ou plus récent tant que l’iPhone reste sous iOS 27 bêta. Ne pas remplacer l’outil de production sans conserver Xcode 26.6 : les deux applications peuvent cohabiter et `xcode-select` permet de choisir explicitement celle du sprint.
2. Dans **Xcode → Settings → Apple Accounts**, connecter le compte appartenant à l’équipe `6HJRVKZU33`. Apple exige un compte associé à l’équipe pour que la signature automatique crée les assets nécessaires : [exécuter sur appareil physique](https://developer.apple.com/documentation/xcode/running-your-app-on-simulated-or-physical-devices).
3. Brancher l’iPhone par câble, le déverrouiller, accepter **Trust** si demandé et attendre que Device Hub termine la préparation. Le mode développeur est déjà activé sur l’appareil audité.
4. Relancer le préflight jusqu’à obtenir un profil Ricochey, `ddi_services: true`, un tunnel opérationnel et l’UDID présent dans le profil.

Apple limite le nombre d’appareils enregistrables par famille et par année. Le script ne déclenche donc jamais cette opération implicitement : [distribution aux appareils enregistrés](https://developer.apple.com/documentation/xcode/distributing-your-app-to-registered-devices).

## Build, inscription explicite et lancement

Après reconnexion du compte :

```bash
./ios-device-qa.sh build --allow-provisioning-updates
```

Si le portail ne connaît pas encore l’appareil, et seulement après avoir décidé d’utiliser un slot annuel :

```bash
./ios-device-qa.sh run \
  --allow-provisioning-updates \
  --allow-device-registration
```

`--allow-device-registration` est refusé sans `--allow-provisioning-updates`. Le build est Debug, local et signé Apple Development ; aucune archive de distribution n’est créée.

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
- Modes tactiles **1 DOIGT** et **CLASSIQUE**, avec boost, Atelier, Pause et Quit.
- Stages contenant petits triangles, ouvertures mobiles et passages bas ; toute collision impassable est P0.
- Mode silencieux, écouteurs, interruption audio, haptique activée/désactivée.
- Force-quit en run, reprise exacte, absence de double récompense.
- Build public : aucun admin ; build Release : arguments de capture refusés.

Le simulateur et les répétitions Web restent utiles pour le cadrage, mais Apple rappelle qu’ils ne reproduisent pas toutes les caractéristiques ni les performances d’un appareil physique : [Running your app on simulated or physical devices](https://developer.apple.com/documentation/xcode/running-your-app-on-simulated-or-physical-devices).
