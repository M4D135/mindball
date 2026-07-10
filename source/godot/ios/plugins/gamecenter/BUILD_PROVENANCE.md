# Godot Game Center — build Ricochey

- Projet amont : `godot-sdk-integrations/godot-ios-plugins`.
- Commit plugin : `caafb2c7fbfb5c72a64f163c76449274fa49abaa` (10 juillet 2026).
- Source Godot utilisée pour les headers : tag `4.7-stable`, commit `5b4e0cb0fd279832bbdd69fed5354d4e5ad26f88`.
- Outils : Xcode 26.6, SDK iPhoneOS 26.5, SCons 4.10.1.
- Cible produite : iOS 16 minimum, arm64 appareil, `release_debug` et `release`.
- Le patch reproductible est conservé dans `gamecenter-ios16-modern.patch`.

## Modernisation appliquée

- remplacement de l'ancien `GKScore reportScores` par `GKLeaderboard.submitScore` ;
- score entier 64 bits et contexte non signé jour UTC + version des règles ;
- identifiant de soumission renvoyé dans chaque événement pour acquitter exactement la bonne entrée hors ligne ;
- événements de fin d'envoi redistribués sur la file principale ;
- contrôleurs Game Center et identité du joueur migrés vers les API modernes disponibles avec iOS 16 ;
- minimum de compilation aligné sur le preset Ricochey iOS 16.

## Reconstruction

À partir du commit amont ci-dessus, appliquer le patch avec `git apply --unidiff-zero gamecenter-ios16-modern.patch`, placer les sources Godot 4.7 exactes dans `godot/`, puis exécuter :

```bash
scons target=release_debug arch=arm64 simulator=no plugin=gamecenter version=4.0 target_path=bin-godot47/
scons target=release arch=arm64 simulator=no plugin=gamecenter version=4.0 target_path=bin-godot47/
xcodebuild -create-xcframework -library bin-godot47/libgamecenter.arm64-ios.release_debug.a -output gamecenter.debug.xcframework
xcodebuild -create-xcframework -library bin-godot47/libgamecenter.arm64-ios.release.a -output gamecenter.release.xcframework
```

## Empreintes des bibliothèques

```text
414807b5548387fbc8463e57525fdb1d97eb21cdc1cd055af92a28de48b45ce4  gamecenter.debug.xcframework/ios-arm64/libgamecenter.arm64-ios.release_debug.a
e46e373e274497a9c0a9def3b9e3bab1857da7997706c360794537fb4f573812  gamecenter.release.xcframework/ios-arm64/libgamecenter.arm64-ios.release.a
```

Le plugin est distribué sous licence MIT, reproduite dans `LICENSE`. Les binaires doivent être reconstruits et revalidés à chaque mise à niveau de Godot, du plugin ou du minimum iOS.
