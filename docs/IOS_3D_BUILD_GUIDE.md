# 📱 Guide build iOS 3D — Ricochey

Deux voies pour la version iOS 3D natif. La **voie A (Godot)** réutilise 100% du cœur fourni.

---

## Voie A — Godot 4.7 + renderer Mobile/Metal (RECOMMANDÉ, réutilise tout)
Le cœur (`source/godot/core/`) et la logique sont déjà en Godot. On change juste le **renderer** et on **refait le rendu en 3D**.

### Prérequis Mac
- **Xcode** (App Store) — ouvre-le une fois.
- **Godot 4.7** macOS — https://godotengine.org/download/macos/
- Un **Apple ID** (gratuit OK pour tester sur ton iPhone ; payant 99$/an pour TestFlight/Store).

### Étapes
1. Copie `source/godot/` sur le Mac, ouvre `project.godot` dans Godot 4.7.
2. **Renderer** : Project Settings → Rendering → Renderer → `mobile` pour le mobile (Metal). Desktop = `forward_plus`.
3. **Refais le rendu 3D** (le `main.gd` 2D actuel = projection `_draw`) : crée une scène 3D (Camera3D + WorldEnvironment + meshes) qui lit `game.gd` et place les nœuds aux coords du §3 du DESIGN_DOC. Garde le look flat (§5) : parois unshaded, fond noir, fog léger, reflets seulement sur la bille.
4. **Export → iOS** : Project → Export → preset iOS → Bundle ID `com.m4d135.ricochey` → renseigne ton **App Store Team ID** (Xcode → Settings → Accounts) → Export le **projet Xcode**.
   - ⚠️ L'export iOS de Godot **doit se faire sur macOS** (échoue en headless/Linux). C'est pour ça qu'on passe le pack sur le Mac.
   - Icônes : il faut au moins l'icône 1024×1024 (+ 120/152/167/180). Génère-les depuis un logo.
5. **Xcode** : ouvre le `.xcodeproj` → onglet **Signing & Capabilities** → **Automatically manage signing** → choisis ton **Team**.
6. Branche l'iPhone (USB), sélectionne-le, **▶ Run**. 1ère fois : Réglages iPhone → Général → VPN et gestion → fais confiance au certif dev.

---

## Voie B — Unity / Unreal (si tu veux un autre moteur)
- **Porte le cœur** (`core/*.gd`) en C# (Unity) ou C++ (Unreal). C'est de la logique pure (pas d'API moteur) : faisable. Garde le **RNG bit-exact** (`rng.gd`) à l'identique.
- Refais le rendu 3D selon le DESIGN_DOC.
- Plus de boulot que la voie A (réécriture du cœur), mais accès aux features 3D haut de gamme.

> ⚠️ **Le web n'est PAS une cible 3D** : les navigateurs tournent en WebGL (pas de Forward+/Vulkan), d'où le choix 2D pour le web. Le 3D, c'est natif (iOS/Steam/PC).

---

## Steam (bonus, depuis la même base Godot)
- Export PC natif (Linux/Windows/Mac) en `forward_plus`. Intègre le SDK Steamworks (achievements, cloud).
- Le rendu 3D fait pour iOS marche aussi sur desktop (Forward+).

---

## Checklist de fidélité (vs `reference_captures_original/`)
- [ ] Parois pleines couleur unie, sol/plafond plus foncés
- [ ] Jonctions blanches (anneaux + arêtes), pas de damier
- [ ] Murs = dalles pleines + TROU NOIR rectangulaire + liseré blanc, collés à un bord (sauf iris/slide mobiles)
- [ ] Palette qui cycle tous les 4 niveaux
- [ ] Fond noir, bille métal, raquette translucide
- [ ] 3 vies en billes métal, score LED rouge 7-seg
- [ ] Murs multi-cartes + paddle ennemi (backlog)
- [ ] Disco/thèmes animés + briques cassables (gardés)
