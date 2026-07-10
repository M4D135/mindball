# games-lab / Ricochey

Jeux: prototypes, Godot, web games, exports sources.

# 📦 RICOCHEY — PACK COMPLET (à transférer sur le Mac)

Tout pour reprendre Ricochey et en faire la version **iOS moteur 3D**.

## Contenu
```
RICOCHEY_PACK/
├── README.md                          ← tu es ici
├── docs/
│   ├── DESIGN_DOC.md                  ← ⭐ LA grosse doc de design (lis ça en 1er)
│   ├── LIGHT_CORRIDOR_REFERENCE.md    ← recherche sur l'original (cible de fidélité)
│   ├── IOS_3D_BUILD_GUIDE.md          ← comment lancer le build iOS 3D
│   ├── CONVERSATION_LOG.md            ← ⭐ TOUTE la conversation (92 retours David verbatim + décisions)
│   └── MASTER_RICOCHEY.md             ← historique/journal complet du projet
├── source/godot/                      ← le PROJET (maquette web 2D = implémentation de référence)
│   ├── core/                          ← ⭐ CŒUR réutilisable (logique pure, déterministe, testé)
│   ├── main.gd + render/              ← rendu 2D de réf (à refaire en 3D)
│   └── tests/                         ← garde-fous + golden (bit-exact)
├── reference_captures_original/       ← 13 captures de l'ORIGINAL (Amiga 1990)
└── maquette_captures/                 ← le look actuel de la maquette 2D
```

## Par où commencer (sur le Mac)
1. Lis **`docs/DESIGN_DOC.md`** (spec complète) + **`docs/LIGHT_CORRIDOR_REFERENCE.md`** (la cible).
2. Regarde **`reference_captures_original/`** (à reproduire) vs **`maquette_captures/`** (où on en est).
3. Le **CŒUR** (`source/godot/core/`) est réutilisable tel quel (logique pure, déterministe) — porte-le ou garde Godot et change juste le renderer.
4. Choisis ton moteur 3D (Godot Forward Mobile/Metal recommandé = réutilise 100% du cœur ; sinon Unity/Unreal = porter le cœur).
5. Refais le **rendu en 3D** d'après §3 + §5 + §13 du DESIGN_DOC.
6. Code les **2 features backlog** (murs multi-cartes + paddle ennemi) — §6 du DESIGN_DOC.

## La maquette en ligne (référence vivante)
La version web 2D tourne sur **ricochey.estrasse.fr** — joue-la pour le feel (contrôles, vitesse, look) avant de porter.

## Règle d'or
**Garde le cœur déterministe** (RNG bit-exact). Même seed → même couloir. Ça te permet de tester que ton rendu 3D affiche EXACTEMENT le même niveau que la maquette 2D.

---

## État du projet (juin 2026)

Le projet est **bien plus avancé** que ce que la structure ci-dessus suggère. La « maquette web 2D à porter » est devenue une **implémentation de référence**, et la **cible iOS 3D est en cours** :

- **Cœur déterministe refactorisé** (`core/`) : dimensions découlées du rendu via `WorldConfig`, `step` tick-pur (temps calculé, pas accumulé), `hash_seed` bit-exact UTF-16, aim assist isolé au joueur humain. Reproductible (validé par `tests/test_robustness.gd`).
- **Rendu 3D natif** (`main3d.gd`, ~1650 lignes) : couloir néon, bille chrome (reflection probe), bloom/SSR/god-rays, vignette, FOV punch, écrans stylisés. Renderer **Mobile (Metal)** pour iOS.
- **Build iOS** (`build-ios/`) : `.pck` + `Ricochey.xcodeproj` régénérés depuis le code à jour. Bundle `com.m4d135.ricochey`, cible iPhone. Voir `docs/IOS_3D_BUILD_GUIDE.md` + le bloc signature ci-dessous.
- **Tests** (`source/godot/run-tests.sh`) : 32 garde-fous, dont le golden TS bit-exact, le tactile, l'onboarding, l'accessibilité, la reprise atomique, les médailles, la carte, le pacing, le feedback et les budgets de rendu. Détails : `source/godot/tests/README.md`.
- **Continuité mobile** : profil 3D persistant, progression XP/éclats et reprise au dernier stage validé après fermeture ou crash, sans double récompense.
- **Campagne lisible** : carte interactive de 13 chapitres, médailles par stage, prochain palier accessible et relecture des chapitres terminés.
- **Pacing mobile** : récupération de vies après validation, plein de départ à chaque chapitre et pics des niveaux 7/9 lissés, sans énergie ni achat de vies.
- **Confort sonore** : son et vibrations désactivables séparément, réglages persistants, raccourci `M` sur ordinateur et session iOS respectant le mode silencieux.
- **Performance mobile** : profil FLUIDE prudent sur Web tactile inconnu, maillages réutilisés, géométrie chrome allégée et budget p99/draw calls/mémoire vérifiable. Baseline : `docs/PERFORMANCE_BASELINE_2026-07-10.md`.
- **Scrum continu web-first** : backlog, Definition of Done et trajectoire macOS/iOS/Windows/Linux dans `docs/SCRUM_CONTINU.md`.

### Lancer les tests
```bash
cd source/godot && ./run-tests.sh          # 32 tests verts
./run-tests.sh --regen                      # recaler le golden étendu après un chgt de génération
```

### Signature iOS (l'étape qui demande une action manuelle)
Le headless export ne peut PAS ajouter le compte Apple (auth interactive). Procédure :
1. `open source/godot/build-ios/Ricochey.xcodeproj`
2. Target **Ricochey → Signing & Capabilities → ✅ Automatically manage signing → Team = ciantemar@me.com (6HJRVKZU33)**
3. Destination = iPhone branché → ▶ Run. 1re fois : iPhone → Réglages → Général → VPN & gestion → confiance développeur.

> ⚠️ La slice simulateur de `libgodot` est x86_64-only (template Godot) → sur Mac Apple Silicon, tester sur **device** (slice arm64 ✓), pas sur simulateur.
