# Ricochey

Ricochey est un jeu d’arcade 3D Godot 4.7, développé web-first puis exporté depuis la même base vers iOS/iPadOS, macOS, Windows et Linux. Le cœur de jeu est déterministe et séparé du rendu et des adaptateurs de plateforme.

## État actuel

- Build Web 134 jouable en wide et portrait, avec contrôles souris, clavier et tactiles.
- Rendu 3D Mobile/Metal déjà implémenté dans `source/godot/main3d.gd`.
- Tutoriel, accessibilité, sauvegarde atomique, reprise de run, carte 50 stages, médailles, audio/haptique et profil FLUIDE intégrés.
- 33 tests headless couvrant gameplay, goldens, mobile, persistance, accessibilité, pacing, performance et exports.
- Exports Release vérifiés : Linux x86_64, Windows x86_64, macOS universel arm64/x86_64 et iOS arm64.
- Projet Xcode configuré pour `com.m4d135.ricochey`, iOS 16, iPhone+iPad, A12 minimum et distribution App Store.

Le projet est compilable sur toutes les cibles. Il n’est pas encore publiable en boutique : les certificats de distribution, la notarisation macOS, la signature Windows, StoreKit et les essais physiques restent nécessaires.

## Démarrage rapide

```bash
cd source/godot
./run-tests.sh
/Applications/Godot.app/Contents/MacOS/Godot --path .
```

La scène de démarrage est `main3d.tscn`.

## Contrôles

- Souris : déplacer la raquette.
- `Q` ou clic : avancer/lancer.
- `S` ou clic droit : boost.
- `D` : basculer WIDE/PORTRAIT sur ordinateur.
- `M` : son oui/non.
- `Espace` : lancer, `P` : pause, `R` : rejouer.
- Mobile SIMPLE : un doigt dirige, avance automatique, bouton ou double tap pour booster.

## Exports natifs

Depuis macOS :

```bash
cd source/godot
./build-native.sh all
./build-native.sh ios --skip-tests
```

Le script valide les architectures, compile le projet iOS sans signature, crée les archives desktop et écrit leurs SHA-256 dans `source/godot/build/packages/`. Voir `docs/IOS_3D_BUILD_GUIDE.md` et `docs/NATIVE_RELEASE_AUDIT_2026-07-10.md` pour les étapes de signature et de publication.

## Documents principaux

- `docs/DESIGN_DOC.md` : design et identité du jeu.
- `docs/SCRUM_CONTINU.md` : backlog et revues de sprint.
- `docs/PERFORMANCE_BASELINE_2026-07-10.md` : budget de rendu mesuré.
- `docs/APP_STORE_MONETIZATION.md` : modèle achat unique et travail StoreKit restant.
- `source/godot/PLAN.md` : architecture et état technique du portage.

## Principe de développement

Le Web reste le laboratoire rapide. Les cinq plateformes utilisent le même `source/godot/core/`; toute divergence de système doit rester derrière `source/godot/platform/`. Une modification de génération n’est acceptée qu’avec mise à jour explicite des goldens et mesure de son impact gameplay.
