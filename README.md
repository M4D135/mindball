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
