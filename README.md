# RICOCHEY

Jeu d'arcade 3D en Godot 4.7 : on renvoie une bille d'acier avec une raquette translucide au fond d'un couloir néon infini, en franchissant des murs percés d'ouvertures et en cassant briques et obstacles pour avancer toujours plus loin. Hommage au *Light Corridor* (Amiga, 1990).

**Jouable en ligne : [ricochey.estrasse.fr](https://ricochey.estrasse.fr)** (portail Estrasse Play). Exports iOS (bundle `com.m4d135.ricochey`), web, macOS, Linux et Windows.

---

## Gameplay

Le tunnel est **continu et généré en streaming** : les sections apparaissent devant, sont purgées derrière ; passer un stage est un compteur, jamais un rechargement. On avance dans le couloir en maintenant (clic gauche / S / 2 doigts sur mobile), avec un **boost** (clic droit / D / pinch) qui élargit le champ de vision. Le mouvement de la raquette au moment de l'impact donne de l'**effet (spin/lift)** : la balle courbe sa trajectoire en vol, façon ping-pong.

### Les murs et obstacles

- **Murs (gates)** percés d'ouvertures de formes variées (rectangle, rond, triangle, losange…) : fixes, **iris** (qui s'ouvrent/ferment), **slide** (qui glissent), **grow**, portes temporisées, murs **multi-ouvertures**.
- **Murs de briques cassables** avec points de vie et fissures lumineuses visibles à chaque coup.
- **Obstacles mobiles** : bumpers, guillotines, obstacles électriques, briques flottantes, blocs de coin.
- **Aimants** qui dévient la trajectoire de la balle.
- **Boss tous les 10 stages** (avec loot d'aide : multiball, twin, glue…), stage-défi tous les 4, passages thémés tous les 5.

### Power-ups (générés dans le couloir)

`life` (vie), `bigger` (raquette élargie), `twin` (seconde raquette), `pierce` (la balle perce les murs), `shield`, `x2` (score) — plus deux malus : `fast` et `fog`. La balle peut aussi devenir **multiball** (jusqu'à 6 billes) et la raquette **glue** (colle la balle).

### Règles

- **Campagne de 50 stages** : franchir le stage 50 = victoire (« Ultimate Light »). Un mode **endless** (arcade infini) existe aussi.
- 3 vies, 3 continues, combos avec hit-stop sur les gros impacts, score et compteur de murs cassés.
- 3 difficultés (easy / normal / hard).
- **Codes de stage réversibles** (7 caractères base36) pour reprendre où on veut.
- **Anti-coast** : un joueur passif perd vite — c'est garanti par un test.

### Modes de campagne (écran titre)

| Mode | Contenu |
|---|---|
| `official` | Niveaux faits main (pack auteur, 50 slots) |
| `generated` | « IA 50 » : pack de 50 niveaux générés/validés, **embarqué dans le binaire** (`core/official_levels.gd`) |
| `infinite` | Génération procédurale sans fin (par seed) |
| `personal` | Les niveaux du joueur, créés dans l'éditeur |

Après 10 s d'inactivité au titre, une **démo attract** se lance (le bot joue la campagne, façon borne d'arcade).

### Progression persistante

Profil sauvegardé (écriture atomique, anti-corruption : un profil falsifié ne crashe jamais) : meilleur stage, éclats (shards), XP/niveau, **skins de balle et de raquette** achetables avec les éclats, succès, options.

---

## L'éditeur de niveaux LIVE

L'édition se fait **directement dans la vue 3D du jeu**, pas sur une carte 2D abstraite : on avance/recule dans le couloir (scrub) et on pose murs, obstacles, loots et aimants sur un plan de construction devant soi, avec placement sur grille (type Minecraft — on tape une case). Un mur se pose plein puis se **creuse au glissé** (rubber-band). Le tout est piloté par :

- `source/godot/level_editor.gd` (~2 700 lignes) — le « cerveau » : pack, outils, sélection, inspecteur, thèmes, import/export JSON ;
- `source/godot/editor3d.gd` — la couche 3D : gizmos dans le couloir, placement au tap.

Les packs se **partagent entre joueurs par code à 6 caractères** (lisible à voix haute — pas de I/L/O/0/1) via un mini-serveur HTTP.

---

## Rendu 3D et audio

- **`source/godot/main3d.gd`** (~3 400 lignes) — rendu 3D natif : renderer **Mobile (Metal)** sur iOS, Forward+ desktop, GL Compatibility web. Couloir 4 parois flat (fidélité Amiga), bille chrome avec **reflection probe**, glow/bloom néon, god-rays, SSR, ombres de contact au sol, trail et particules, screen-shake, **FOV punch au boost** (jusqu'à 120°), fissures lumineuses sur les briques, bannières « STAGE N » en relief, deux niveaux de qualité de rendu (weak/strong).
- **`source/godot/hud3d.gd`** — HUD fidèle Amiga : score/temps en LED rouge 7-segments, vies en sphères métal.
- **`source/godot/platform/audio.gd`** — audio **100 % procédural, zéro fichier** : chaque son est synthétisé en GDScript (PCM 16-bit stéréo) — le « ting » de bille d'acier avec timbre variable selon le **matériau touché** (métal, verre, bois, pierre, cristal), hauteur modulée par vitesse et profondeur, panoramique stéréo selon la position, cache pré-rendu anti-GC pour iOS.
- **`source/godot/platform/commerce.gd`** — façade StoreKit : 5 stages gratuits, IAP `full_game` et `level_editor` (déverrouillage dev impossible en build App Store).

## Le cœur déterministe

`source/godot/core/` est une **simulation pure** (sans rendu ni son) qui n'émet que des événements, à pas fixe de 1/120 s en **ticks purs** (le temps est calculé, jamais accumulé). RNG mulberry32 et hash de seed FNV-1a bit-exact avec l'implémentation TypeScript d'origine : **même seed → même couloir**, sur toutes les plateformes. Le bot d'IA (`core/demo_bot.gd`) est partagé entre la démo attract et les tests.

## Tests et QA

```bash
cd source/godot && ./run-tests.sh       # 22 tests headless verts
./run-tests.sh --regen                  # recale le golden étendu après un changement délibéré de génération
GODOT=/chemin/godot ./run-tests.sh      # binaire explicite (sinon ~/bin/godot, PATH, ou l'app Mac)
```

- **Goldens** : conformité bit-exacte avec le cœur TS d'origine (`level_ref.json`, gelé) + golden étendu Godot (`level_ref_ext.json`, re-calable). Détails : `source/godot/tests/README.md`.
- **Garde-fous structurels** : reproductibilité (2 runs identiques), anti-coast, jouabilité de chaque mur de la campagne.
- **Bot QA honnête** : `DemoBot.human_speed = true` donne au bot une vitesse de raquette finie — il rate et il perd, il ne triche jamais. `tests/qa_sweep.gd` balaie les 50 stages en isolation, `tests/campaign.gd` joue une partie complète à 3 vies. Verdict du dernier balayage (2026-07-09, `docs/DIFFICULTY_SWEEP_2026-07-09.md`) : **aucun niveau cassé**.
- `tests/shot.gd` : capture PNG du rendu pour validation visuelle.

---

## Structure du repo

```
ricochey-pack/
├── source/godot/            ← LE projet Godot 4.7 (scène principale : main3d.tscn)
│   ├── core/                ← cœur déterministe (game, level, ball, paddle, rng, demo_bot,
│   │                          progression, stagecode, official_levels = pack IA 50 embarqué)
│   ├── main3d.gd/.tscn      ← rendu 3D natif + boucle de jeu
│   ├── hud3d.gd             ← HUD LED 7-segments
│   ├── level_editor.gd      ← éditeur live (cerveau + HUD tactile)
│   ├── editor3d.gd          ← éditeur live (couche 3D, gizmos)
│   ├── platform/            ← audio procédural, persistance disque, commerce (IAP)
│   ├── main.gd + render/    ← implémentation de référence 2D historique (la maquette web)
│   ├── tests/               ← 22 tests + goldens + outils QA (qa_*.gd, shot.gd)
│   ├── web-extra/           ← habillage du site web (CSS/JS injectés dans le build web)
│   ├── run-tests.sh         ← lance tous les tests headless
│   ├── deploy-to-vps.sh     ← export web + rsync vers ricochey.estrasse.fr (vérif de hash)
│   └── export_presets.cfg   ← presets iOS / Web / macOS / Linux / Windows
├── levels/                  ← packs de niveaux JSON (dont ricochey_official_50_20260705.json,
│                              source du pack « IA 50 ») + sauvegardes horodatées des appareils
├── server/                  ← level_share_server.py : partage de niveaux par code 6 caractères
│                              (stdlib pure, POST /api/levels → code, GET /api/levels/<code>)
├── fetch-levels.sh          ← rapatrie les niveaux d'un appareil (ipad|iphone|mac) via devicectl
├── push-levels.sh           ← pousse un pack vers un appareil (avec backup auto de la cible)
├── docs/                    ← design doc, guide build iOS, plans, analyses, sweep de difficulté
├── maquette_captures/       ← captures de la maquette
└── reference_captures_original/ ← 13 captures du jeu original (référence visuelle)
```

> ⚠️ Les documents de `docs/` peuvent être **en retard sur le code** (le projet avance vite) : en cas de doute, le code fait foi.

## Lancer en local

Nécessite **Godot 4.7**.

```bash
# Jouer (éditeur Godot ou en direct) :
godot --path source/godot

# Ou headless — import initial des ressources (obligatoire avant tout run headless) :
godot --headless --path source/godot --import

# Balayage QA des 50 stages (bot honnête) :
godot --headless --path source/godot --script res://tests/qa_sweep.gd
```

## Exports

- **iOS** : preset `iOS` → `build-ios/Ricochey.xcodeproj`, bundle `com.m4d135.ricochey`. L'export headless ne peut pas signer : ouvrir le `.xcodeproj` dans Xcode, activer la signature automatique, puis Run sur device (la slice simulateur du template Godot est x86_64-only → tester sur appareil réel en Apple Silicon). Guide complet : `docs/IOS_3D_BUILD_GUIDE.md`.
- **Web** : `source/godot/deploy-to-vps.sh` — export release Web, injection de `web-extra/`, empaquetage des builds desktop en téléchargements, rsync vers le VPS et **vérification du hash** du `.pck` distant.
- **Niveaux ↔ appareils** : `./fetch-levels.sh ipad|iphone|mac` et `./push-levels.sh <pack.json> ipad|iphone|mac` (via `xcrun devicectl`, avec backup automatique avant push et relance de l'app).

## Serveur de partage de niveaux

`server/level_share_server.py` : un fichier, stdlib Python uniquement. `POST /api/levels` (pack JSON, 512 Ko max) renvoie un code type `K4TZ9W` ; `GET /api/levels/<code>` renvoie le pack. Le jeu l'utilise via les boutons « Partager à un ami » / « Importer ami » de l'éditeur.

---

## Production

Le jeu est **en ligne** sur [ricochey.estrasse.fr](https://ricochey.estrasse.fr), servi par le portail Estrasse Play, avec les builds desktop en téléchargement sur la page.
