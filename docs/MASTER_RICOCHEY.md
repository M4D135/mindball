# 🎮 MASTER — Ricochey (clone 3D de The Light Corridor, Godot)

> ## 🔄 PIVOT FINAL 2026-06-27 (lire en premier — remplace le pivot précédent)
> **Décision David** : on est REVENU à la **version committée 2D** (`git HEAD aa9412b`, `main.tscn`), qui était « le bon clone profond ». Tout le travail 3D/natif/iOS/streaming de la session est **sauvegardé dans `git stash@{0}`** (rien perdu). Le plan :
> - **Phase 1 (en cours)** : maxer la **web 2D** → maquette fidèle + riche. Déployée sur `ricochey.estrasse.fr` (rsync `--rsync-path="sudo rsync"` vers `ddd@57.131.41.21:/srv/ricochey.estrasse.fr/public/` — le `deploy-to-vps.sh` a été stashé).
> - **Phase 2** : je prépare un **pack iOS complet sur le Bureau** (projet + specs + assets + design doc).
> - **Phase 3 (David)** : il fait la version **iOS moteur 3D** à partir du pack.
>
> **Look = pseudo-3D solide façon Amiga** (PAS de raycasting littéral — un couloir vu de face s'y prête mal ; c'est de la projection perspective `_draw`, ultra-léger, tourne partout). Le rendu est dans `main.gd` (`_shell()` = parois, `_draw_gate()` = murs, `_cycle_color()` = palette).
>
> **Fait sur la base committée (Phase 1)** :
> - Parois PLEINES couleur unie (sol/plafond foncés) + jonctions BLANCHES + profondeur ; cap du fond (plus de carré noir au point de fuite).
> - Palette **256 qui cycle tous les 4 niveaux** (`_cycle_color`, HSV).
> - Murs = dalles PLEINES OPAQUES + **TROU NOIR** rectangulaire + liseré blanc (`_draw_gate`).
> - **Pas de mur-fenêtre** flottant pour les murs STATIQUES (edge-snap dans `gate_gap`, golden intact) — MAIS on **garde** les fenêtres dynamiques iris/slide/grow (variables/mobiles = voulues).
> - **3 vies** (`START_LIVES=3`), **balle pinball-rapide** (`INITIAL_VZ=1500`, `MAX_VZ=3400`), **vrai boost** (`FAST_FACTOR=2.8`).
> - **Multitouch** ajouté dans `main.gd` (`_input` + branche tactile dans `_gather_input`) : 1 tap=lancer / 1 maintenu=raquette (drag relatif) / 2=avance / 3=boost ; anti-souris-fantôme (`_touchMode`) ; raquette CENTRÉE en entrant en "ready".
> - **Déjà présent + gardé** (David aime) : disco/strobe/pulse + sols thémés (`floors.gd`, `light_mode`), briques cassables Arkanoid (`_add_brick_wall`, kind "brick"), fenêtres variables/mobiles (iris/slide/grow).
>
> **BACKLOG maquette (demandes David, à coder)** :
> 1. **Murs MULTI-CARTES** : grille de plaques qui apparaissent/disparaissent (n'existe pas encore en 2D).
> 2. **Paddle ENNEMI** : adversaire temporaire (quelques sec) qui renvoie la balle (l'infra `twin`=helper existe mais c'est pas ça — faire un ennemi qui renvoie). 
> 3. HUD LED rouge 7-seg · annonce STAGE (l'annonce sur mur existe déjà via `label`).
> 4. Puis pack iOS Bureau.
>
> ⚠️ Bumps vitesse/vies/boost = constantes, golden inchangé. Tests `./run-tests.sh` restent verts.



> ## 🔀 PIVOT 2026-06-27 (lire en premier)
> - **Web DROPPÉ** (David : « tout buggé, vire la »). Code gardé (rien supprimé), aucun deploy web. La version flat web (gl_compatibility) reste exportable mais hors focus.
> - **FOCUS = NATIF Forward+ (PC/5090) + iOS natif (Metal)**. Le renderer premium est conditionné par `_is_forward_plus()` dans `main3d.gd` : Forward+/Mobile → sky+SSR(desktop)+SDFGI(desktop)+sonde réflexion+glow+MSAA4x+ombres ; gl_compatibility → flat.
> - **Godot migré 4.4.1 → 4.7** (symlink `~/bin/godot` → `~/.local/godot47/...`, `project.godot` `rendering_method="forward_plus"` + `.mobile="mobile"`). Tests 100% verts en 4.7.
> - **Binaire natif** : `build/ricochey.x86_64` (Forward+, plein écran, tourne sur la RTX 5090). Re-build : `godot --headless --path . --export-release "Linux" build/ricochey.x86_64`.
> - **iOS** : projet iOS-ready (icônes `ios_icons/`, bundle `com.m4d135.ricochey`, preset configuré). ⚠️ **L'export iOS échoue en headless/Linux (blank config error — limite Godot)** → **faire l'export depuis l'éditeur Godot sur le MacBook** (`192.168.1.128`). ZIP source + `GUIDE_iOS_RICOCHEY.md` envoyés à David. Team ID placeholder `0000000000` dans le preset → mettre le vrai dans Xcode.
> - **Cache web racine CORRIGÉ** : Caddyfile `header / Cache-Control "no-cache"` ajouté (le `/index.*` ne couvrait pas `/` → David restait bloqué sur r7 des heures).
> - **Streaming premium (Sunshine+Tailscale)** : installés sur la 5090 (`app-dev.lizardbyte.app.Sunshine.service`, Tailscale `david-5090`=100.65.237.63). App « Ricochey » ajoutée. `sunshine.conf`: `csrf_allowed_origins` + `origin_web_ui_allowed=wan`. **Bloqué** : 5090 headless (pas d'écran à capturer) + Tailscale relais-only + PC de David = Windows pro (antivirus bloque). Utilisable plus tard depuis appareil perso.
> - Bugs gameplay corrigés cette session : audio câblé dans main3d (était absent), raquette recentrée en « ready », collision murs (bord borné), **désync collision virée** (`is_dyn=false` : plus de toggling visuel qui matchait pas la physique → fini les rebonds sur trous), lag (loading ne pré-génère plus 100 stages → tableau petit), FPS affiché en gros, version right-alignée.
> - **iOS = renderer Mobile** : SSR/SDFGI gardés desktop-only (`if not OS.has_feature("mobile")`), sinon Forward Mobile plante.



> Doc de reprise complet. Dernière maj : **2026-06-27 ~14:45**. Version en ligne : **3D r22**.
> Projet : **Ricochey** (dépôt canonique `EstrasseMolle/ricochey-pack`) · **Godot 4.4.1** · **Godot-only**. L'ancien projet Tunnelball est retiré et ne doit plus être utilisé.
> **En ligne : https://ricochey.estrasse.fr/** (build Godot Web déployé).

---

## ⚡ TL;DR pour reprendre vite
- Le jeu est un **clone 3D de The Light Corridor** (Infogrames 1990, Amiga). On a **pivoté de la 2D vers la 3D** dans cette session (sur demande de David).
- **Le rendu 3D = `main3d.gd`** (scène `main3d.tscn`, racine Node3D). Il **réutilise 100% du cœur `core/game.gd`** (physique/collisions/score/génération inchangés, testés). La 2D (`main.gd`/`main.tscn`) est **conservée dans le repo** (rien supprimé, règle #1) mais n'est plus la scène principale.
- **Scène principale** = `res://main3d.tscn` (cf `project.godot` `run/main_scene`).
- **Renderer = gl_compatibility** (forcé dans `project.godot`, indispensable pour la 3D sur le **web mobile**). ⚠️ En gl_compatibility : pas de ReflectionProbe, glow/MSAA chers → on rend **FLAT** (façon Amiga).
- Tests : `./run-tests.sh` doit rester **100% vert**. Si on touche la **génération** (`core/level.gd`) → **régénérer le golden** : `/home/david/bin/godot --headless --path . --script tests/regen_level_ref.gd`.

---

## 🗂️ Fichiers clés (3D)
| Fichier | Rôle |
|---|---|
| `main3d.gd` | **LE renderer 3D** : Camera3D + WorldEnvironment + meshes. Tunnel (parois pleines + grille blanche), murs (gates), balle, raquette, obstacles, power-ups, aimants. Input tactile + clavier. Page LOADING. |
| `main3d.tscn` | Scène principale (Node3D + script). |
| `render3d/hud3d.gd` | **HUD** (CanvasLayer) : bande noire du bas = billes-vies (g) · TIME orange (c) · SCORE LED rouge (d). + STAGE/BEST en haut-gauche, **VERSION en gros vert haut-droite**, COMBO, messages centraux (loading/title/ready/gameover). Afficheur **LED 7-segments** maison. |
| `core/game.gd` | **Cœur** (réutilisé de la 2D) : sim pure, `step(dt, inp)`, gates/obstacles/powerups/magnets, `ensure_field()` (génération par **lots GEN_BATCH=30**), `pregen_step(k)` (pré-charge pour la page loading), pouvoirs stockés (shatter/reculer/smash), shatter (18 mini-billes). |
| `core/level.gd` | Génération procédurale (`gen_chunk`) + **cellules de mur** : `GATE_COLS=4`, `GATE_ROWS=3`, `gate_cell_open(g,col,row,t)`, `gate_open_cells(g,t)` (état des plaques dynamiques). |
| `core/constants.gd` | Dimensions/vitesses. `HALF_W/H`, `INITIAL_VZ=1050` (boule rapide), `START_LIVES=3`, `STAGE_SPAN`, `DRAW_DISTANCE`. |
| `research/lc/LIGHT_CORRIDOR_REFERENCE.md` | **Réf sourcée de l'original** (équipe d'agents : WebSearch + 2 Claude + grok + qwen). À LIRE avant de toucher au look/gameplay. |

---

## 🎨 Look (fidélité Light Corridor — RÈGLES David, NON négociables)
- **Couloir** = grandes **PAROIS PLEINES couleur unie** (flat, façon Amiga 16/256 couleurs) + **4 arêtes** + **anneaux espacés** (nested rectangles, `RING=900`). **PAS** de grille longitudinale sur les parois.
- **Sol + plafond plus FONCÉS** que les parois latérales.
- **Quadrillage blanc** = **SEULEMENT sur les murs DYNAMIQUES** (grille de plaques qui s'ouvrent/ferment). Les **murs pleins statiques** = panneau solide + ouverture, **AUCUNE ligne de grille**. (~1/4 des murs dynamiques, cf `is_dyn` dans `_rebuild_gates`.)
- **Ouverture à franchir = TROU NOIR** rectangulaire (juste le contour).
- **Palette qui cycle** : `lc_themes` = 24 teintes mono réparties (golden ratio), **change tous les 4 niveaux** (fidèle à l'esprit ; David voulait « plus de couleurs 256 qui bouclent »).
- **HUD** = bande noire bas : **billes métal = vies** (g) · **TIME** LED orange (c) · **SCORE** LED rouge 7-seg (d).
- **Fond** quasi-noir teinté. **Fog léger** (0.006) → on voit loin, la grille converge (plus de carré noir).
- À ÉVITER (pas dans l'original) : glow/bloom néon, reflets temps réel, MSAA lourd, gradients modernes, tunnel rond, grille longitudinale sur parois pleines.

---

## ⚙️ Perf (CRUCIAL — « 3D Amiga simple, ça doit pas ramer »)
- **Stripé** (r21) : **glow OFF**, **pas de ciel/radiance**, **MSAA OFF** (FXAA seul), **ReflectionProbe retiré**. → render flat léger, FPS multiplié.
- Meshes dynamiques (murs/liserés/raquette) en **ImmediateMesh** (buffers réutilisés, pas de re-création/frame) + **PackedArrays**.
- `RDIST=2800` (distance de rendu des murs) ; tunnel/corridor recolorés par **uniform `tint`** (pas de rebuild de mesh par stage).
- **Page LOADING** : pré-charge **100 niveaux** (`LOAD_STAGES=100`, `pregen_step(8)`/frame) au démarrage → zéro saccade de génération en jeu. Au-delà, `ensure_field()` génère par lots de 30.

---

## 🕹️ Contrôles
- **Tactile (web mobile)** : **1 doigt = raquette** (DRAG RELATIF — bouge du déplacement du doigt, pas de téléport ; au relâchement la raquette GÈLE, aucune réassignation à un autre doigt) · **2 doigts = avance** · **3 doigts = boost** · **4 doigts = pouvoir stocké** · **tap court = lancer/rejouer**.
- **PC / Mac** : souris/flèches = raquette · **Q = avancer** · **S = boost** · **D = wide/portrait à tout moment** · **M = son** · clic gauche avance/lance · clic droit boost.
- Fullscreen demandé au 1er contact (où supporté ; iOS Safari limité).
- Paysage → mode PC/wide (couloir s'élargit).

---

## 🚀 Déploiement + ⚠️ LE PIÈGE DU CACHE
- `./deploy-to-vps.sh` (export Web + rsync vers amiga VPS `ddd@57.131.41.21:/srv/ricochey.estrasse.fr/public`). `--no-build` pour skip l'export.
- Caddy sert en static avec **`Cache-Control: no-cache, must-revalidate`** sur `/index.*` (corrigé cette session).
- **MAIS** : l'iPhone de David **cache quand même** l'ancienne version (Safari ignore le no-cache sur une page déjà cachée). **Preuve à chaque fois** : comparer `sha256` du `index.pck` local vs `curl https://ricochey.estrasse.fr/index.pck` → ils matchent = le VPS est à jour.
- **SOLUTION pour David** : taper une URL NEUVE `ricochey.estrasse.fr/?vNN` (bump NN à chaque deploy). Le `?vNN` = URL inédite → Safari recharge du serveur. Le **numéro de VERSION s'affiche EN GROS (vert) en haut-droite** + sur l'écran titre pour vérifier qu'on est à jour.
- TODO permanent : auto cache-bust (redir Caddy `/`→`/?v=N`, ou versionner les fichiers) pour ne plus dépendre du `?vNN` manuel.

---

## 🤖 Dreamteam (agents)
- `codex` (CLI, `codex exec --dangerously-bypass-approvals-and-sandbox`), `grok` (CLI), `claude` (CLI), `qwen` local (`curl 127.0.0.1:8081`), + sous-agents Claude (Agent tool) + WebSearch.
- Sessions tmux `ricochey-dt` (fenêtres codex/cells/density/…). Codex a fait : retrait casse-briques, densité, mode shatter, pouvoirs stockés, cellules de mur (`gate_cell_open`).
- L'équipe a établi la **réf Light Corridor** (`research/lc/LIGHT_CORRIDOR_REFERENCE.md`).

---

## 📌 Faits gameplay importants (issus de la recherche sur l'original)
- The Light Corridor = **jeu de FRANCHISSEMENT D'OUVERTURES, PAS un casse-briques** → casse-briques **retiré**. **3 vies.** 50 niveaux, couleur change tous les 4. Balle MÉTAL, raquette translucide, 2 vitesses de lancer. Obstacles : murs multi-plaques, portes ascenseur, panneaux qui suivent, barrières électriques, boss.

---

## ✅ Reste à faire (demandes David en attente)
1. **Config des touches dans un menu** (S/D remappables).
2. **Page de présentation** soignée (titre).
3. **Loading masqué** : écran « STAGE COMPLETE » + comptage du score pendant qu'on charge le lot suivant (anti-saccade mid-jeu).
4. **Annonce STAGE** = gros texte pixel-bloc peint sur un mur (l'original montre « STAGE 23 » sur une paroi).
5. **Boss qui BOUGE** (créature au point de fuite, cf capture).
6. **Portes ascenseur H/V** (plaques pleine-largeur/hauteur qui coulissent) + panneaux qui suivent la raquette.
7. **Vraie collision multi-plaques** (actuellement collision = ouverture simple ; les cellules dynamiques sont VISUELLES. Pour rendre les plaques bloquantes : codex avait câblé `gate_cell_open` dans `game.gd` mais ça cassait le bot → reverté ; refaire avec un bot/garde-fou adapté).
8. **Auto cache-bust** permanent (cf section déploiement).

---

## 🧪 Commandes utiles (depuis `godot/`)
| Quoi | Commande |
|---|---|
| Tests (100% vert) | `./run-tests.sh` |
| Régénérer golden (si gen change) | `/home/david/bin/godot --headless --path . --script tests/regen_level_ref.gd` |
| Capture gameplay (Xvfb + bot) | `RICOCHEY_SHOT_PLAY=1 ./capture-shots.sh <dir> <N>` |
| Export + deploy | `./deploy-to-vps.sh` (ou `--no-build`) |
| Vérifier que le VPS est à jour | comparer `sha256sum build-web/index.pck` et `curl -s https://ricochey.estrasse.fr/index.pck \| sha256sum` |
| Binaire Godot | `/home/david/bin/godot` |

---

## 🍏 iOS (en TOUT DERNIER, sur Mac)
La 3D **brillera en natif** (vrais reflets/ombres, 0 lag — pas la limite gl_compatibility du web). Export iOS Godot → Xcode (compile que sur Mac). Monétisation simulée câblée (autoloads StoreManager/MonetizationManager/AdsManager). Doc : `monetization/IOS_NATIVE_SETUP.md`. Bundle : `com.m4d135.ricochey`.

---

## 📜 Historique des versions (3D, cette session)
r1 1er rendu 3D · r4 uniform recolor (anti-hitch stage) · r6 reflets ciel + fil-de-fer viré · r7 ImmediateMesh + MSAA · r8 fix relâchement raquette · r10 jonctions restaurées + boule rapide · r11 HUD original · r12 multi-plaques + densité · r15 cellules visuelles · r16 grille blanche + voir loin · r19 parois pleines + anneaux espacés · r20 murs pleins sans grille · **r21 strip effets (flat Amiga rapide) + page loading 100 levels + touches S/D** · **r22 redeploy propre**.
