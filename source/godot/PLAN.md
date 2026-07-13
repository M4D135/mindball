# Portage Ricochey → Godot 4.7 (gros projet, par étapes TESTABLES)

Source de vérité = `../web/src/` (TypeScript, Canvas2D, qui marche : 16 tests verts, déployé
web/iOS/Linux). On porte **par étapes**, chacune **vérifiée en headless** contre la version TS,
pour ne JAMAIS avancer à l'aveugle. Lancer les tests : `./run-tests.sh`.

Moteur : binaire Godot 4 (sur Luke/Linux : `~/bin/godot` → 4.4.1 stable ; sur le Mac :
`/Applications/Godot.app/Contents/MacOS/Godot`). `run-tests.sh` auto-détecte le binaire
(`$GODOT`, sinon `~/bin/godot`, sinon `godot`/`godot4` du PATH).
Test d'un fichier : `~/bin/godot --headless --path godot/ --script res://tests/test_X.gd`.

## Principe
- Le **cœur** (logique pure : RNG, génération, physique, règles) se porte presque 1:1 (math/logique)
  et se VÉRIFIE numériquement contre le TS (mêmes seeds → mêmes niveaux → mêmes positions).
- Le **rendu** (Canvas2D → `CanvasItem._draw()` de Godot) et la **plateforme** (input/audio/storage)
  sont des réécritures plus profondes, validées visuellement + tests de non-régression.

## Étapes
- [x] **1 — Fondation** : `core/rng.gd` (mulberry32 + hashSeed, BIT-EXACT ✅) · `core/constants.gd` ✅.
- [x] **2 — Génération** : `core/level.gd` (genChunk complet : gates/obstacles/aimants/bonus/boss +
      helpers gateGap/obstacleCenter/obstacleActive/matOf/stageLight/isBoss/isChallenge). VÉRIFIÉ
      BIT-EXACT vs TS ✅ : `tests/test_level.gd` compare l'empreinte de 58 chunks (2 seeds × 29 stages
      couvrant tutoriel/easy/rampe/tous les déblocages/archétypes défi/boss/master) = 11502 valeurs,
      toutes identiques au vrai `level.ts` transpilé. Référence figée dans `tests/level_ref.json`
      (régénérable via le bundle esbuild de `web/src/core/level.ts`, cf §Régénérer la référence).
- [x] **3 — Physique & règles** : `core/ball.gd` · `core/paddle.gd` · `core/input_state.gd` ·
      `core/game.gd` (step/substep, collisions gates+obstacles, advance-gate, vies/score/combo,
      power-ups, boss, aimants, 2 joueurs, continues) · `core/demo_bot.gd` (IA) · `core/stagecode.gd`
      (codes de stage, BIT-EXACT vs TS) · `core/progression.gd` (profil + sanitisation anti-corruption).
      VÉRIFIÉ par garde-fous structurels `tests/test_game.gd` : le bot navigue ≥ 8 stages sur 2 seeds
      (balles bornées, pas de crash) + un joueur PASSIF fait game-over ≤ stage 7 (no-coast/anti-farm).
      `tests/test_stagecode.gd` (bit-exact) + `tests/test_progression.gd` (sanitisation). 6/6 verts.
      NB : pas de bit-exact sur les trajectoires longues (sin/cos/hypot divergent légèrement entre
      runtimes → chaos des rebonds) ; on teste des PROPRIÉTÉS, comme les garde-fous TS.
- [ ] **4 — Rendu** : `render/` — projection perspective (project/corner/fade/fogA), tunnel, murs,
      balle, raquette, boss, power-ups, **HUD docké**. Node de dessin custom (`_draw`).
- [ ] **5 — Plateforme** : input (InputEvent : tactile/souris/clavier), audio (AudioStreamPlayer),
      storage (`user://` ConfigFile), orientation.
- [ ] **6 — Intégration** : scène principale + boucle `_process` (pas fixe FIXED_DT), assemblage.
- [ ] **7 — Tests & export** : porter les 16 garde-fous en GDScript headless ; exports iOS/PC/web.

- [~] **4 — Rendu** : `render/projection.gd` (project + computeViewport, port de projection.ts/
      viewport.ts) + `main.gd::_draw` FONCTIONNEL : tunnel perspective (anneaux), murs avec trou
      animé (gateGap), obstacles (boss/bumper/électrique colorés), power-ups, balle, raquette, HUD
      (stage/score/vies + overlays ready/pause/gameover/démo). ✅ JOUABLE + validé visuellement
      (capture headless via Xvfb/llvmpipe, stage 3 OK). ⏳ RESTE le port 1:1 du polish de
      renderer.ts (1526 l) : bloom, FX/particules, dancefloor, HUD docké riche, formes de trous.
- [x] **5 — Plateforme** : input clavier/souris → InputState ✅ · **audio** `platform/audio.gd`
      (AudioFx : synthèse procédurale PCM, son par matériau métal/verre/bois/pierre/cristal, 14 SoundType,
      pan/depth/speed, réverbe/limiteur, mute immédiat, haptique réglable et silence iOS) câblé sur `game.events` ✅ · **storage** `platform/storage.gd` (`user://` JSON
      atomique, robuste corruption, branché à progression) câblé dans le runtime 3D (profil, difficulté,
      checkpoint de stage, reprise et crédit idempotent au game-over) ✅.
      Tactile SIMPLE/CLASSIC, orientation, resize responsive et réglages feedback persistants ✅.
- [x] **6 — Intégration** : `main.tscn` + `main.gd::_process` (boucle, pas fixe via Game.step) reliant
      Game↔render↔input↔audio↔storage + mode démo (bot). Scène de lancement.
- [~] **7 — Exports** : **Web/wasm** (`build-web/`) ✅, pipeline natif commun ✅, Linux x86_64 ✅,
      Windows x86_64 + PCK séparé ✅, macOS universel arm64/x86_64 ✅ et iOS arm64/Xcode App Store ✅.
      Régénérer et contrôler : `./build-native.sh all`. ⏳ RESTE : certificats de distribution,
      notarisation macOS, signature Windows, produits App Store Connect/TestFlight et validation sur appareils réels.

Outil : `tests/shot.gd` = capture PNG headless du rendu (`xvfb-run ~/bin/godot --path . --script
res://tests/shot.gd`), pour valider visuellement sans display.

## État
Étapes 1-6 FAITES + 7 partielle. Le port Godot est un **jeu complet jouable** : cœur vérifié
bit-exact, rendu perspective (lumière/glow/HUD/boss/effets), input clavier+souris, **audio**
procédural par matériau, **persistance** `user://`, **mode démo**, **exports PC Linux + Web**.
42 tests Godot couvrent le cœur, les goldens, les plateformes, le tactile, le catalogue d'épisodes, l'onboarding, l'accessibilité, la reprise, les médailles, la carte, le pacing, le défi quotidien, Game Center hors ligne, le feedback, StoreKit asynchrone, les mesures locales opt-in, les budgets de rendu, les captures boutique, la QA appareil, les contrats d'export et le dossier App Store. Les pages Support/Confidentialité bilingues, les métadonnées FR/EN, la matrice TestFlight à preuves, les répétitions iPhone/iPad et le manifeste iOS sont prêts pour audit local. RESTE : playtests réels,
polish renderer 1:1, profilage mobile et signatures stores. Lancer : `~/bin/godot --path godot/` ou
`./build-native.sh all` depuis `source/godot/`.
Commandes desktop : souris=raquette, clic/Q=avancer, clic droit/S=boost, D=horizontal/vertical, M=son, Espace=lancer,
R=rejouer, P=pause, C=reprendre, N=nouvelle partie et 5=défi quotidien au titre. Mobile NORMAL par défaut : un doigt vise, deux avancent et trois boostent. En mode 1 DOIGT, le contact maintenu dirige et avance, tandis que le relâchement arrête le couloir ; bouton/double tap
pour le boost et bouton pause. Le Web est désormais
le laboratoire principal avant les exports finaux macOS, iOS, Windows et Linux. Options visuelles et sensorielles :
palette DALTONIENNE, runes de bonus et HUD 124 %, persistants sur toutes les plateformes. Le dernier
stage validé peut être repris après fermeture ou crash sans doubler XP/éclats. La carte CARTE expose
13 chapitres, les trois médailles de chaque stage et le prochain palier jouable. Les validations
récupèrent progressivement des vies et chaque nouveau chapitre restaure le socle de cinq vies.
Le menu public sépare trois épisodes fixes de 50 stages et Infini procédural. L'Épisode 1 embarque le pack actuel généré puis retouché ; les Épisodes 2 et 3 restent inactifs jusqu'à leur passe manuelle. Le défi UTC sélectionne cinq niveaux dans cinq paliers de l'Épisode 1, impose NORMAL sans continue et conserve localement best, tentatives et série de participation. Sur iOS, chaque nouveau best est répliqué vers un leaderboard Game Center via une file atomique ; Web et desktop restent entièrement locaux. Les résumés d'équilibrage de stage sont désactivés par défaut, sans identifiant ni date, plafonnés à 256 et exportés uniquement sur geste du joueur.
Le profil FLUIDE est désormais le défaut prudent des appareils tactiles inconnus ; son banc stage 8
borne p99, draw calls, primitives et mémoire vidéo avant chaque optimisation mobile.

## Régénérer la référence (`tests/level_ref.json`)
Si `web/src/core/level.ts` change, régénérer l'empreinte de référence (sinon le test compare à
l'ancienne version). Le générateur est versionné dans `tests/genref.ts` (import relatif du vrai
`level.ts`) :
```bash
cd godot/tests
npx --yes esbuild@0.21.5 genref.ts --bundle --platform=node --format=cjs --outfile=/tmp/gr.cjs
node /tmp/gr.cjs > level_ref.json
```
`genref.ts` importe `genChunk`/`hashSeed` du vrai `level.ts` et sort, pour chaque (stage, seed), une
empreinte numérique plate de tous les champs (gates/obstacles/powerups/magnets) — encodage IDENTIQUE
côté GDScript dans `tests/test_level.gd::_fp` (mapping kind→code documenté aux deux endroits).
Requiert juste `npx`/node (pas besoin du `node_modules` de `web/`).
