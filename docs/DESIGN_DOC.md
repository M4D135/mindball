# 🎮 RICOCHEY — Document de Design Complet (pour build iOS 3D)

> Spec complète du jeu pour porter Ricochey en **moteur 3D natif iOS**. La maquette **web 2D** fournie
> dans `source/godot/` est l'**implémentation de référence** : tout le CŒUR (physique, génération, règles)
> y est, indépendant du rendu, et **réutilisable tel quel** ou comme spec exacte. Le rendu, lui, est à
> refaire en 3D (le 2D de référence est de la projection perspective `_draw`).

---

## 1. Concept
Clone de **The Light Corridor** (Infogrames 1990, Amiga). On lance une **bille métal** dans un **couloir
qui file dans l'écran**, on **avance** à son rythme, on **franchit des ouvertures** dans des murs, et on
**rattrape la bille au retour** avec une **raquette** dans le plan le plus proche. Rater = perdre une vie.
Mélange **timing / franchissement / squash / casse-brique**. Cf `LIGHT_CORRIDOR_REFERENCE.md`.

---

## 2. Architecture (À RÉUTILISER tel quel)
Le code est séparé **CŒUR (logique pure) ↔ RENDU**. Pour le build 3D, **garde le cœur, refais le rendu**.

### Cœur (réutilisable, indépendant du moteur) — `source/godot/core/`
| Fichier | Rôle |
|---|---|
| `game.gd` | Simulation pure : `step(dt, input)`, état (bille(s), raquette, vies, score, stage), tunnel continu généré en streaming, événements émis (Array `events`) consommés par le rendu/son. **Aucun rendu.** |
| `level.gd` | Génération procédurale déterministe (`gen_chunk(stageIndex, seed)`) + `gate_gap(gate, t)` (ouverture courante, animée), types de murs/obstacles, briques. |
| `constants.gd` | Toutes les constantes (dimensions monde, vitesses, vies, distances). Voir §11. |
| `ball.gd`, `paddle.gd` | Entités. |
| `rng.gd` | RNG déterministe **bit-exact** (même seed → même niveau partout). |
| `input_state.gd` | Struct d'entrée : `paddleX/Y` (∈[-1,1]), `advance`, `advanceFast`(boost), `throttle`, `launch`, etc. |
| `progression.gd`, `stagecode.gd` | Progression + codes de stage. |

> **Le cœur est en GDScript mais c'est du calcul pur** : facile à porter en Swift/C#/C++ (pas d'API moteur).
> Les **tests** (`source/godot/tests/`) valident le bit-exact vs la version TypeScript d'origine — garde-les comme spec.

### Rendu (À REFAIRE en 3D) — `source/godot/main.gd` + `source/godot/render/`
Le 2D de référence dessine en projection perspective (`_draw`). En 3D natif tu places de vrais nœuds 3D
aux coordonnées que le cœur calcule (voir §3).

---

## 3. Système de coordonnées & projection
- Monde : **section carrée** `x ∈ [-HALF_W, HALF_W]`, `y ∈ [-HALF_H, HALF_H]` (y vers le BAS positif), `z` = profondeur (depth) qui augmente vers le loin.
- `playerZ` = position d'avance du joueur. Les objets ont un `z` absolu ; à l'écran on affiche `zr = z - playerZ` (profondeur relative).
- La **raquette** est au plan joueur (zr=0). La **bille** vole en z. Les **murs** arrivent vers le joueur quand il avance.
- **Projection 2D de réf** : `Projection.project(x, y, zr)` → point écran + échelle (point de fuite central, perspective forte).
- **En 3D** : caméra reculée regardant -Z ; un objet à (x, y, zr) se place en `(x*S, -y*S, -zr*S)` avec une échelle S (ex 0.01). Le couloir = 4 quads (parois) de zr=0 à zr=DRAW_DISTANCE.

---

## 4. Boucle de jeu & mécaniques
- **États** : `title → ready (bille collée à la raquette) → playing → (gameover|win)`. Pause possible.
- **Lancer** : tap / clic / espace → la bille part. (Original : 2 vitesses lent/rapide ; ici tap = lancer.)
- **Avancer** : le joueur fait défiler le couloir (2 doigts / clic gauche maintenu / S). **Boost** = avance rapide (3 doigts / clic droit / D). On peut stopper pour s'aligner.
- **Rebond** : la bille rebondit sur les parois (x/y) et sur les murs/obstacles au fond → **revient** vers le joueur.
- **Franchir une ouverture** = la bille (et idéalement la raquette) passent par le TROU NOIR du mur → combo + points. Frôler le bord = bonus near-miss.
- **Rattraper** : quand la bille revient au plan joueur, la **raquette** doit la couvrir, sinon **perte de vie** (bille ré-attachée, reprise au point d'arrêt).
- **3 vies** (`START_LIVES=3`). Vies affichées en billes métal (HUD).
- **Retour de proximité** : un rebond sur un mur JUSTE devant renvoie la bille plus vite (tension).
- **Scoring** : points au franchissement, combos, frôlements, casse de briques.

---

## 5. Le LOOK (pseudo-3D solide façon Amiga) — voir `maquette_captures/`
- **4 parois PLEINES couleur unie**, légèrement assombries vers le loin (dégradé proche→loin = profondeur). **Sol + plafond plus FONCÉS** que les parois latérales.
- **Jonctions BLANCHES** : anneaux de segment (rectangles) qui reculent + 4 arêtes diagonales blanches.
- **Cap du fond** : remplir le point de fuite d'une couleur très sombre (PAS de carré noir béant).
- **Palette 256 qui cycle tous les 4 niveaux** (`_cycle_color` : HSV, `bloc = (stage-1)/4`).
- **Murs** = dalles PLEINES OPAQUES couleur du thème + **TROU NOIR rectangulaire** + **liseré blanc** autour du trou.
- **Fond NOIR**. Bille **métal brillante** (highlight). Raquette = cadre fin (squash&stretch à l'impact).
- À ÉVITER : tunnel rond, damier sur parois, glow/bloom néon qui lave tout, GI qui éclaire les parois (en 3D : parois en **unshaded**/flat, pas de SDFGI qui inonde).

---

## 6. Catalogue des MURS / OBSTACLES (cf `level.gd` + `render/obstacles.gd`)
**Murs à franchir** (un `gate` = mur plein + ouverture `gate_gap`) :
- **Statique partiel** : ouverture collée à un bord (jamais un trou flottant central — voir l'edge-snap dans `gate_gap`).
- **Iris** (`kind:"iris"`) : ouverture **variable en taille** (se ferme/ouvre).
- **Slide** (`kind:"slide"`) : ouverture **mobile** (coulisse horizontale/verticale).
- **Grow** (`kind:"grow"`) : ouverture qui grandit/rétrécit.
- **Edge / border** : barre pleine-largeur ou pleine-hauteur, ouverture sur un côté (porte ascenseur).
- **Banner** (`label`) : mur avec le **n° de STAGE peint** dessus (annonce).
- **Boss wall** : mur du boss.

**Obstacles** (`render/obstacles.gd`) : boss insecte-robot (6 types + MASTER), bumper néon, guillotine, barrière électrique, mur de coin, **briques cassables Arkanoid** (couleurs disco défilantes, HP), dalle générique.

**Power-ups** : polyèdres wireframe tournants (vie, raquette+grande, +petite=malus, aimant/catch, 2e raquette, ×2 score, slow, pierce, shield, multi-balle, fog).

**Aimants** : bobines qui dévient la bille.

### ⚠️ BACKLOG à coder (demandes David, pas encore en 2D) :
1. **Murs MULTI-CARTES** : grille (ex 4×3) de **plaques** qui **apparaissent/disparaissent** dans le temps ; la bille passe par les cases ouvertes, rebondit sur les plaques fermées. (Une API `gate_cell_open(g,col,row,t)` avait été prototypée en 3D — à refaire proprement avec un garde-fou de jouabilité : garantir un chemin ouvert.)
2. **PADDLE ENNEMI** : une 2e raquette **adverse** apparaît à une profondeur quelques secondes, **suit/intercepte la bille** et la **renvoie** vers le joueur (pic de difficulté). Distinct du `twin` (qui est un helper).

---

## 7. Passages thémés & juice (présents, à GARDER — David aime)
- **Passages thémés** tous les ~5 niveaux : disco / glace / inferno / casino / tempête / void. Chacun a un **sol thémé animé** (`render/floors.gd`) + une **ambiance lumineuse** (`light_mode` : disco/strobe/pulse/dark) qui anime le fond/le décor.
- **Juice** : trail de bille, squash&stretch raquette à l'impact, hit-stop (gel d'image bref), énergie de combo, événement PERFECT, FOV punch, FX vitesse (speed-lines au boost = « warp »), particules de casse, vignette.
- **Audio** procédural (`platform/audio.gd`) : SFX synthétisés par event (rebonds selon matériau, franchissement, frôlement cristallin, casse, zap, lancer, level-up, game-over) + **musique réactive** au combo/vitesse. (David : musique à l'écran titre, pas en jeu — à ajuster.)

---

## 8. HUD
- Bandeau bas. **Vies = billes métal** à gauche. Score + stage.
- **À FAIRE (fidélité)** : chiffres **LED rouges 7-segments** (score à droite, TIME). Annonce STAGE déjà peinte sur un mur.

---

## 9. Contrôles
**Tactile (mobile + écran tactile) — `_input` + branche tactile de `_gather_input` dans `main.gd`** :
- **1 doigt TAP** (court, peu bougé) = **lancer** la bille.
- **1 doigt MAINTENU + glisse** = **bouger la raquette** (drag RELATIF, pas de téléport ; au relâchement elle gèle).
- **2 doigts** = **avancer**. **3 doigts** = **boost** (avance rapide).
- Anti-souris-fantôme (`_touchMode`). Raquette **recentrée** en entrant en "ready".

**PC** : souris = raquette · clic gauche = lancer/avancer · Maj/clic-droit = boost · S/flèches = raquette · D = démo · P = pause · M = mute.
> ⚠️ Trackpad laptop : les navigateurs n'exposent PAS le multitouch trackpad (events souris seulement). Mobile/écran tactile = multitouch complet.

---

## 10. Plateformes
- **Web 2D** (maquette actuelle, déployée `ricochey.estrasse.fr`) : renderer gl_compatibility, ultra-léger.
- **iOS 3D natif** (objectif David) : refaire le rendu en 3D (Godot Forward Mobile/Metal, Unity, Unreal, ou maison). Le cœur se réutilise. Reflets/ombres possibles en natif (sans la limite WebGL).
- **Steam** : export PC natif possible depuis la même base.

---

## 11. Constantes clés (`core/constants.gd`)
- `HALF_W`, `HALF_H` : demi-section du monde (adaptatif portrait/wide).
- `START_LIVES := 3`
- `INITIAL_VZ := 1500.0` (bille rapide façon flipper) · `MAX_VZ := 3400.0` (plafond) · `FAST_FACTOR := 2.8` (boost)
- `DRAW_DISTANCE`, `STAGE_SPAN` (longueur d'un stage en z), `FIXED_DT` (pas de physique), `BALL_R`, `PADDLE_W/H`.
- Génération : densité de murs/obstacles, grappes, espacement (réglés « pas assez rapide / trop de couloirs vides »).

---

## 12. Déterminisme & tests
- **RNG bit-exact** : même seed (« RICOCHEY ») → même couloir partout. Crucial pour le port (un niveau testé en 2D = identique en 3D).
- `source/godot/tests/` : garde-fous (jouabilité, anti-coast, bornage) + snapshot golden de génération (`level_ref.json`). **Si tu modifies la génération, régénère le golden** (`tests/regen_level_ref.gd`).

---

## 13. Conseils pour le port 3D (iOS)
1. **Réutilise le cœur** (`game.gd`/`level.gd`/…) → porte-le en Swift/C#/C++ OU garde Godot et change juste le renderer en Forward Mobile (Metal).
2. **Le rendu** : caméra reculée, 4 quads de couloir (parois pleines unshaded + couleur du thème), anneaux blancs, murs = quads opaques + trou noir, bille = sphère métal, raquette = cadre.
3. **Garde le look flat** : parois en unshaded (pas de lumière qui les lave), fog léger pour la profondeur, fond noir. Reflets UNIQUEMENT sur la bille (sonde de réflexion / SSR).
4. **Multitouch natif** = direct sur iOS (pas la limite navigateur).
5. **Code les 2 features backlog** (multi-cartes + paddle ennemi) directement en 3D.

---

## 14. Captures
- `reference_captures_original/` : 13 captures de l'**original** Light Corridor (la cible de fidélité).
- `maquette_captures/` : le **look actuel** de la maquette 2D (parois pleines, jonctions blanches, trou noir, profondeur).
