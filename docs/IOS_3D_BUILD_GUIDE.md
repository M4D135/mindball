# Build iOS/iPadOS 3D — Ricochey

Ricochey n’a plus besoin d’être « refait en 3D ». La scène `source/godot/main3d.tscn`, le renderer Mobile/Metal, le gameplay, le HUD et les contrôles tactiles sont déjà communs au Web et aux exports natifs.

## Configuration validée

- Godot 4.7 stable avec templates d’export.
- Xcode 26.6, compilation testée avec le SDK iOS 26.5.
- Bundle ID : `com.m4d135.ricochey`.
- Team ID Apple vérifiée dans le certificat : `GNXSSCX5F5`.
- Déploiement minimum : iOS/iPadOS 16.0.
- Appareils : iPhone et iPad, arm64, socle A12.
- Méthode Release : App Store.
- Icône : PNG RGB 1024 × 1024 sans transparence.

## Générer et contrôler le projet

Depuis la racine du dépôt :

```bash
cd source/godot
./build-native.sh ios
```

Cette commande :

1. lance les 46 tests headless ;
2. exporte `build-ios/Ricochey.xcodeproj` sans fabriquer une IPA prématurée ;
3. inspecte le PCK et interrompt le build si le panneau ou le hash admin y sont présents ;
4. retire du plist les clés caméra, micro et photos vides ajoutées par l’exporteur Godot alors que Ricochey ne demande aucune de ces permissions ;
5. valide le plist, l’entitlement `com.apple.developer.game-center` et le manifeste de confidentialité sans tracking ni collecte déclarée ;
6. vérifie les catégories d’API à motif obligatoire et leurs motifs attendus, puis l’identité du manifeste réellement empaqueté ;
7. compile une app Release arm64 sans signature dans `build-ios/dd-release/Build/Products/Release-iphoneos/Ricochey.app` ;
8. vérifie que StoreKit 2, GameKit, Swift et les symboles d’initialisation des deux plugins sont liés.

Pour répéter seulement l’export et la compilation :

```bash
./build-native.sh ios --skip-tests
```

Le binaire produit à cette étape est un contrôle technique. Il n’est ni signé ni envoyable sur l’App Store.

## Construire l’app iOS Admin

Pour tester God Mode, l’accès complet et l’éditeur directement dans la version native :

```bash
cd source/godot
./build-native-admin.sh ios
```

La commande exporte `build-ios-admin/RicocheyAdmin.xcodeproj`, vérifie que les ressources Admin sont réellement dans le PCK, puis compile une app Debug arm64 non signée. Cette app utilise `com.m4d135.ricochey.admin`, afin de ne pas remplacer l’app publique `com.m4d135.ricochey` sur un appareil de développement.

Cette variante est un outil local : elle retire les capacités In-App Purchase et Game Center pour être signable par la Personal Team. Ne pas l’archiver, ne pas l’envoyer sur TestFlight et ne jamais utiliser son projet pour une soumission App Store. L’app commerciale continue d’être générée exclusivement par `./build-native.sh ios`, conserve StoreKit/Game Center et refuse toute ressource Admin.

## Tester sur un iPhone ou un iPad

Commencer par le préflight reproductible :

```bash
cd source/godot
./ios-device-qa.sh preflight
```

Il sépare les blocages de code, compte Xcode, profil, OS/DDI et connexion appareil sans modifier le compte Apple. Le workflow complet de build signé, installation, lancement et matrice à preuves est décrit dans `docs/IOS_DEVICE_QA.md`.

1. Ouvrir `source/godot/build-ios/Ricochey.xcodeproj` dans Xcode.
2. Sélectionner la target **Ricochey**, puis **Signing & Capabilities**.
3. Activer **Automatically manage signing**, choisir la Personal Team `GNXSSCX5F5` du compte Apple connecté et confirmer que Game Center est autorisé pour l’App ID public.
4. Dans **Product → Scheme → Edit Scheme**, régler l’action **Run** sur **Debug** ; conserver **Archive** en **Release**.
5. Brancher l’appareil, le sélectionner comme destination, puis lancer avec **Run**.
6. Au premier essai, activer le mode développeur et approuver le certificat sur l’appareil si iOS le demande.

Le test sur appareil physique est obligatoire pour valider Metal, les safe areas, les rotations, le mode silencieux, les vibrations, la chauffe et la mémoire réelle.

Avant ce test, `./capture-store-previews.sh` produit dix répétitions locales marquées PREVIEW afin de contrôler les compositions aux formats iPhone/iPad. Elles ne remplacent jamais les captures système de l’app signée. Voir `STORE_CAPTURE_WORKFLOW.md` pour les arguments Xcode Debug de cadrage et la procédure finale.

## TestFlight et App Store

Avant chaque upload :

1. incrémenter la version marketing et surtout le numéro de build dans le preset iOS ;
2. relancer `./build-native.sh ios` ;
3. ouvrir le projet Xcode ;
4. vérifier l’équipe, le certificat Apple Distribution et le profil App Store ;
5. sélectionner **Any iOS Device (arm64)** ;
6. lancer **Product → Archive** ;
7. dans Organizer, choisir **Distribute App → App Store Connect → Upload**.

Une adhésion Apple Developer active, un certificat de distribution valide et l’application créée dans App Store Connect sont nécessaires.

## Prérequis commerciaux encore ouverts

- Créer les deux achats non consommables dans App Store Connect et tester achat, attente, restauration et remboursement en sandbox.
- Créer le leaderboard quotidien récurrent `com.m4d135.ricochey.daily`, l’associer à l’app et tester connexion, score, mode avion, reprise et changement de jour sur appareil signé.
- Confirmer l’identité légale, activer `support@ricochey.estrasse.fr`, puis déployer les pages Support/Confidentialité préparées dans le build Web.
- Reporter dans App Store Connect la réponse App Privacy candidate « Données non collectées », la classification d’âge et les notes de revue après audit du binaire signé.
- Produire les captures iPhone/iPad selon la matrice et importer les métadonnées boutique FR/EN préparées.
- Passer TestFlight interne puis externe sans crash ni perte de sauvegarde.

Le dossier opérationnel se trouve dans `APP_STORE_SUBMISSION.md`. Le détail et les blocages des autres plateformes sont suivis dans `NATIVE_RELEASE_AUDIT_2026-07-10.md`.
