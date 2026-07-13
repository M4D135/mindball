# Audit des livrables natifs — 10 juillet 2026, mis à jour le 13 juillet 2026

## Verdict

La base unique Godot produit désormais les quatre familles natives sans fork de gameplay. Les binaires sont techniquement compilables et leurs architectures sont vérifiées. Ils ne doivent pas encore être présentés comme des livrables boutique : les signatures de distribution, les essais physiques et les services commerciaux restent à terminer.

| Cible | Résultat automatisé | État distribution |
|---|---|---|
| iOS/iPadOS | Projet Xcode App Store, iOS 16, iPhone+iPad, A12, arm64 ; StoreKit 2, GameKit, entitlement Game Center et Swift liés ; compilation Release sans signature réussie ; préflight appareil/signature et matrice de preuves automatisés | Compte Xcode de l'équipe à reconnecter, profil Ricochey à créer, Xcode compatible avec l'iOS 27 bêta de l'iPhone audité, produits/leaderboard App Store Connect, transactions/scores sandbox, TestFlight et recette physique requis |
| macOS | `.app` universelle x86_64 + arm64 ; lancement headless et intégrité de signature ad hoc validés | Certificat Developer ID, hardened runtime et notarisation requis pour vente directe |
| Windows | PE32+ x86_64 ; PCK séparé et inclus dans le ZIP | Certificat Authenticode et validation SmartScreen requis |
| Linux | ELF x86_64 et archive exécutable générés | Essais Ubuntu/SteamOS et choix du format de distribution requis |

## Contrôles verts

- Godot 4.7 stable et les templates Linux, Windows, macOS, iOS et Web sont installés.
- `./build-native.sh all` reconstruit les cibles depuis `source/godot/`.
- Les scripts GDScript sont compilés dans les exports ; les tests et anciens builds en sont exclus.
- Les cinq presets commerciaux excluent physiquement `admin_panel` et `admin_access` ; le pipeline inspecte chaque PCK ou binaire et échoue si ces ressources réapparaissent.
- Les variantes `Web Admin`, `macOS Admin` et `iOS Admin` possèdent leurs propres presets, la feature `admin_tools` et des répertoires locaux ignorés ; elles ne peuvent pas être confondues avec les paquets publics.
- `build-native-admin.sh` exporte macOS et iOS en Debug, exige la présence des deux ressources Admin et utilise le bundle isolé `com.m4d135.ricochey.admin` ; il ne produit aucune archive de distribution.
- Le contrôle macOS public inspecte désormais `Contents/Resources/Ricochey.pck`, où se trouvent réellement les scripts compilés, plutôt que de se limiter à l’exécutable.
- Le plan de cadrage et `build-store-previews/PREVIEW_ONLY/` sont exclus de tous les presets ; le même contrôle binaire qui protège l’admin refuse aussi ces ressources de répétition.
- Le bundle commun est `com.m4d135.ricochey` sur iOS et macOS.
- L’export iOS utilise l’équipe `6HJRVKZU33`, la méthode `app-store` et l’identité Release `Apple Distribution`.
- Le projet Xcode généré cible réellement `TARGETED_DEVICE_FAMILY = 1,2`, `IPHONEOS_DEPLOYMENT_TARGET = 16.0` et arm64.
- Le plugin StoreKit 2 officiel est recompilé pour Godot 4.7 ; `StoreKit.framework`, Swift et `register_godot_storekit2_types` sont présents dans le binaire final.
- Le plugin Game Center modernisé est recompilé pour Godot 4.7/iOS 16 ; `GameKit.framework`, `gamekit`, l’entitlement et `register_gamecenter_types` sont présents dans l’export final.
- Le runtime n’embarque plus aucun `unlock all` ; achat, attente, annulation, restauration et remboursement suivent un contrat asynchrone testé.
- Les permissions caméra, micro et photothèque ne figurent plus dans le plist final.
- Le manifeste iOS déclare le tracking désactivé, aucune donnée collectée par Ricochey et les motifs d’API requis ; le build vérifie le manifeste exporté puis empaqueté.
- Les mesures d'équilibrage restent sur l'appareil, sont désactivées par défaut, sans identifiant/date/score, bornées à 256 et exportées seulement par geste explicite. L'ancien partage serveur de niveaux est retiré du build boutique.
- Les pages Support/Confidentialité bilingues, les métadonnées FR/EN et la matrice TestFlight sont préparées dans le dépôt pour revue avant publication.
- L’icône boutique est un PNG RGB 1024 × 1024 sans alpha.
- Le binaire macOS contient bien les slices arm64 et x86_64. Sa signature actuelle est ad hoc et valide sur disque.
- Le binaire Windows conserve un PCK séparé, condition nécessaire pour pouvoir signer l’exécutable sans invalider les données embarquées.
- Les archives desktop disposent d’un fichier `SHA256SUMS` reproductible.
- Les contrats des presets, des épisodes, des passages sûrs, du mode admin local, des captures boutique, du pipeline QA appareil, de la séparation physique des artefacts, du dossier de soumission et des données locales sont couverts par la suite complète de 46 tests.

## Limites externes à lever

### iOS/iPadOS

- Confirmer le nom légal du vendeur, activer la boîte `support@ricochey.estrasse.fr` et déployer les URL Support/Confidentialité avant de les saisir dans App Store Connect.
- Refaire l’audit App Privacy sur l’archive signée et confirmer la réponse candidate « Données non collectées » avant soumission.
- Créer les produits `com.m4d135.ricochey.full_game` et `com.m4d135.ricochey.level_editor` dans App Store Connect.
- Valider achat, attente/Ask to Buy, annulation, restauration et remboursement dans le sandbox Apple.
- Activer Game Center sur l’App ID et créer le leaderboard récurrent `com.m4d135.ricochey.daily` dans App Store Connect.
- Valider sur appareil signé l’initialisation du joueur, le score, la file hors ligne, le retry, `RANK` et le passage UTC entre deux occurrences.
- Disposer du certificat/profil Apple Distribution permettant une archive signée.
- Tester sur au moins un iPhone A12/A13 et un iPad : 60 fps, chauffe 15 minutes, mémoire, vibration, silence, rotation et reprise après arrêt forcé.
- Effectuer un cycle TestFlight interne avec collecte des crash logs.

### macOS

- Choisir Mac App Store ou vente directe.
- Vente directe : certificat Developer ID Application, hardened runtime, notarisation Apple et stapling.
- Mac App Store : sandbox, profil de distribution et stratégie d’achats cohérente avec iOS.
- Vérifier clavier/souris/trackpad, plein écran, fenêtré et veille sur Mac Intel et Apple Silicon.

### Windows

- Acheter ou fournir un certificat de signature de code et activer Authenticode dans le pipeline.
- Tester le ZIP signé sur Windows 10 et 11, GPU intégré et dédié, clavier AZERTY/QWERTY et mise à l’échelle 125/150 %.
- Mesurer le comportement SmartScreen et les faux positifs antivirus avant diffusion publique.

### Linux

- Tester l’ELF sur Ubuntu LTS et SteamOS/Proton matériel réel.
- Décider entre ZIP autonome, AppImage, Flatpak ou packaging Steam.
- Documenter les dépendances système et les pilotes graphiques minimums.

## Commandes de référence

```bash
cd source/godot
./run-tests.sh
./build-native.sh all --skip-tests
./build-native-admin.sh all --skip-tests
```

Les archives locales sont créées sous `source/godot/build/packages/`. Elles sont ignorées par Git car elles sont régénérables et ne constituent pas des paquets signés de production.

## Risque résiduel connu

L’exporteur iOS de Godot 4.7 affiche un avertissement interne sur `application/boot_splash/fullsize`. Ajouter cette ancienne clé au projet ne le supprime pas ; elle n’est donc pas conservée. Le projet Xcode et le binaire arm64 compilent malgré cet avertissement. Ce point doit être revérifié lors d’une mise à niveau de Godot.
