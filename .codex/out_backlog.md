Je n’ai rien modifié. Design aligné sur le cœur actuel: `Level` génère des `Dictionary` normalisés, `Game` simule au `FIXED_DT`, les gates sont des plans `z`, et il ne faut jamais insérer des `rng.next()` dans le flux existant sans versionner le golden.

## 1. Murs Multi-Cartes

### Structure `gate`

Ajouter un nouveau `kind: "multi"` dans les gates, sans remplacer `gate_gap()` pour les anciens murs.

```gdscript
{
  "z": ..., "kind": "multi",
  "gridCols": 4, "gridRows": 3,
  "periodTicks": 180,        # animation cellules, en ticks FIXED_DT
  "openTicks": 72,           # duty cycle des cellules libres hors chemin garanti
  "pathSlotTicks": 360,      # durée d'un chemin garanti actif
  "pathOverlapTicks": 30,    # chevauchement avec le chemin suivant
  "pathPhaseTick": ...,
  "patternSalt": ...,
  "pathMasks": [mask0, mask1, mask2], # bitmask de cellules ouvertes garanties
  "pathAxis": "x"            # chemin gauche-droite ou "y" haut-bas
}
```

Chaque bit de `pathMasks` correspond à `idx = row * gridCols + col`. Limiter `gridCols * gridRows <= 31` pour rester sur un `int` simple. Les champs `holeX/Y/W/H` restent remplis par `_gate()` pour compatibilité, mais la collision/render branchent sur `kind == "multi"`.

### Génération déterministe dans `level.gd`

Ne pas consommer le RNG principal déjà utilisé par gates/obstacles/powerups. Utiliser un RNG dérivé par feature:

```gdscript
var mrng := RNG.new((seed ^ RNG.imul(s + 1, 0x9E3779B1) ^ 0x4D2C6DFB) & RNG.M)
```

Insertion conseillée: convertir 0-1 gate existant non spécial par stage, plutôt qu’ajouter trop de densité:

- jamais `label`, `bossWall`, `brickWall`;
- pas tutoriel, pas avant stage 6 ou 8;
- éviter deux multi-gates proches;
- grille choisie selon monde courant: `4x3`, puis réduire si `cellW/cellH` ne passent pas `2 * BALL_R + marge`.

### `gate_cell_open(g, col, row, t)`

Utiliser des ticks, pas un `sin()` booléen, pour éviter les flips de seuil entre plateformes.

```gdscript
static func _tick(t: float) -> int:
  return int(floor(t / C.FIXED_DT + 0.5))

static func gate_cell_open(g: Dictionary, col: int, row: int, t: float) -> bool:
  if col < 0 or row < 0 or col >= g["gridCols"] or row >= g["gridRows"]:
    return false

  var idx := row * g["gridCols"] + col
  var tick := _tick(t)
  var masks: Array = g["pathMasks"]

  var cycle := g["pathSlotTicks"] * masks.size()
  var local := (tick + g["pathPhaseTick"]) % cycle
  var slot := int(local / g["pathSlotTicks"])
  var in_slot := local % g["pathSlotTicks"]

  if (masks[slot] & (1 << idx)) != 0:
    return true
  if in_slot >= g["pathSlotTicks"] - g["pathOverlapTicks"]:
    if (masks[(slot + 1) % masks.size()] & (1 << idx)) != 0:
      return true

  var phase := (g["patternSalt"] + idx * 37 + col * 11 + row * 17) % g["periodTicks"]
  return ((tick + phase) % g["periodTicks"]) < g["openTicks"]
```

### Collision dans `game.gd`

Brancher dans `_collide_gates()` avant `gate_gap()`:

```gdscript
if g.get("kind") == "multi":
  if not Level.gate_multi_blocks_ball(g, b.x, b.y, time, C.BALL_R):
    continue
else:
  var gap := Level.gate_gap(g, time)
  if abs(b.x - gap["x"]) <= gap["hw"] - C.BALL_R and abs(b.y - gap["y"]) <= gap["hh"] - C.BALL_R:
    continue

# identique à aujourd'hui: inversion vz, z = gate.z +/- 1, flashAt, event "gate"
```

`gate_multi_blocks_ball()` doit tester le disque de la bille contre l’union des plaques fermées, pas seulement la cellule du centre. Sinon une bille à cheval entre une case ouverte et une plaque fermée passerait à tort.

Principe:

- calculer les cellules touchées par l’AABB `(x±BALL_R, y±BALL_R)`;
- pour chaque cellule fermée, tester `circle_vs_rect`;
- si intersection: plaque fermée touchée, rebond;
- sinon passage.

### Garde-fou de jouabilité

Définition proposée: un mur multi est jouable si, pour tout tick, les cellules ouvertes contiennent au moins un chemin 4-connexe reliant deux bords opposés, après érosion par `BALL_R + SAFE_MARGIN`.

Algorithme de garantie:

1. Calculer `cellW = 2*HALF_W / cols`, `cellH = 2*HALF_H / rows`.
2. Refuser/réduire la grille si `cellW < 2*BALL_R + SAFE` ou `cellH < 2*BALL_R + SAFE`.
3. Générer 2-3 chemins par marche déterministe:
   - axe `"x"`: partir d’une row, avancer colonne par colonne, parfois monter/descendre d’une case;
   - axe `"y"`: variante transposée;
   - ajouter les cellules intermédiaires lors d’un virage pour garder la connexité.
4. Valider chaque mask par BFS:
   - toutes les cellules du mask sont ouvertes;
   - elles connectent bord gauche-droite ou haut-bas;
   - chaque passage orthogonal garde une largeur érodée suffisante.
5. `gate_cell_open()` force toujours le chemin actif ouvert, avec overlap au changement de chemin. Les cellules hors chemin peuvent clignoter librement.

Pour le bot et l’aide au tir, ne pas faire retourner à `gate_gap()` un “trou plein écran”. Ajouter plutôt `gate_aim_gap(g,t)` ou faire que `gate_gap()` des multi-gates retourne la cellule centrale du chemin actif le plus proche du centre.

## 2. Paddle Ennemi

### Données

Le plus propre: générer des marqueurs dans `level.gd`, puis garder l’état actif dans `Game`.

```gdscript
# Level.gen_chunk()
"enemyPaddles": [
  {
    "z": gate_z - 700.0,
    "duration": 4.5,
    "halfW": 95.0,
    "halfH": 70.0,
    "maxSpeed": 430.0,
    "reactionTicks": 18,
    "errorAmp": 55.0,
    "id": deterministic_id
  }
]
```

Dans `Game`:

```gdscript
var enemyMarkers: Array = []
var enemy := Paddle.new()
var enemyActive := false
var enemyZ := 0.0
var enemyTtl := 0.0
var enemyMaxSpeed := 0.0
var enemyErrorAmp := 0.0
var enemyId := 0
```

Ajouter ces champs à `_fresh_run()`, `_capture()`, `_restore()`. Le `twin` reste inchangé: helper au plan joueur; l’ennemi est une raquette adverse à profondeur `enemyZ`.

### Spawn déterministe

Génération:

- pas avant stage 6-8;
- jamais boss/challenge dense au début;
- choisir un gate candidat, placer l’ennemi avant ce gate (`gate.z - 650/800`) pour éviter qu’il renvoie la bille derrière un mur injuste;
- utiliser un RNG dérivé ou un hash, jamais le RNG principal.

Activation dans `_substep()`:

```gdscript
for marker in enemyMarkers:
  if marker.get("used"): continue
  var depth := marker["z"] - playerZ
  if depth > 450.0 and depth < 1800.0 and _has_outgoing_ball_before(marker["z"]):
    _activate_enemy(marker)
    marker["used"] = true
    break
```

### IA de poursuite

À chaque fixed substep:

- cible seulement une bille `vz > 0` située avant `enemyZ`;
- prédit son point au plan `enemyZ`, avec repli par parois comme `DemoBot._fold`;
- ajoute une erreur déterministe par slots de ticks, pas `randf()`;
- limite le déplacement par `maxSpeed * dt`.

```gdscript
var t_hit := (enemyZ - b.z) / b.vz
var px := fold(b.x + b.vx * t_hit, C.HALF_W - C.BALL_R)
var py := fold(b.y + b.vy * t_hit, C.HALF_H - C.BALL_R)

var noise := deterministic_noise(enemyId, int(time / C.FIXED_DT) / 24)
px += noise.x * enemyErrorAmp
py += noise.y * enemyErrorAmp

enemy.x = move_toward(enemy.x, clamp(px, -limX, limX), enemyMaxSpeed * dt)
enemy.y = move_toward(enemy.y, clamp(py, -limY, limY), enemyMaxSpeed * dt)
```

Le côté “pas parfait” vient de trois freins: vitesse bornée, réaction bruitée par slots, taille modérée.

### Collision / renvoi

Nouvelle fonction `_collide_enemy_paddle(b)` après gates/obstacles, uniquement si `b.vz > 0`.

```gdscript
var crossing := b.prevZ < enemyZ and b.z >= enemyZ
if crossing and enemy.covers(b.x, b.y, C.BALL_R):
  var speed := minf(C.MAX_VZ, maxf(abs(b.vz) * 1.05, C.INITIAL_VZ))
  var travel := maxf(0.2, (enemyZ - playerZ) / speed)

  # renvoi vers une zone proche du joueur, pas tir létal parfait
  var tx := paddle.x + deterministic_error(enemyId, time_tick).x * paddle.eff_hw() * 0.65
  var ty := paddle.y + deterministic_error(enemyId, time_tick).y * paddle.eff_hh() * 0.65

  b.vx = clampf((tx - b.x) / travel, -C.MAX_SIDE_V, C.MAX_SIDE_V)
  b.vy = clampf((ty - b.y) / travel, -C.MAX_SIDE_V, C.MAX_SIDE_V)
  b.vz = -speed
  b.z = enemyZ - 1.0

  enemyActive = false # un seul renvoi: pic de difficulté, pas boucle punitive
  _emit("enemyPaddle", enemyZ - playerZ, _sp(b), b.x, b.y)
```

Fin de vie: désactiver si TTL écoulée, après hit, si `playerZ > enemyZ + 80`, ou sur `_serve_ready()` / perte de vie.

### Rendu minimal

Dans `main.gd`, dessiner après obstacles et avant balles:

- si `enemyActive` et `0 < enemyZ-playerZ < DRAW_DISTANCE`;
- rectangle projeté rouge/orange, cadre blanc fin, remplissage rouge translucide;
- petit flash sur event `"enemyPaddle"`;
- pas de texte explicatif in-game.

## Déterminisme / Golden

- Ne jamais ajouter des `rng.next()` au flux existant de `gen_chunk()`.
- Utiliser RNG dérivé par feature ou hash pur.
- Versionner l’activation: `contentVersion` / feature flags. Par défaut, les tests golden actuels restent identiques; en v2, porter la même logique côté TS, étendre `_fp()` aux nouveaux champs, puis régénérer `level_ref.json`.
- Toutes les animations logiques multi-cartes et enemy doivent être en ticks `FIXED_DT`, pas en temps frame/rendu.

## Plan d’implémentation + tests

1. Ajouter constantes/normaliseurs `multi` et `enemyPaddles`, feature flags, sans activation.
2. Implémenter `gate_cell_open()`, génération des `pathMasks`, validation BFS érodée `BALL_R`.
3. Brancher collision multi-gate + rendu plaques.
4. Ajouter markers enemy, état `Game`, spawn/update/collision/expire, capture/restore.
5. Ajouter rendu minimal enemy.
6. Tests: `gate_cell_open` garantit un chemin sur plusieurs cycles; collision ouverte/fermée; golden v1 inchangé puis golden v2 étendu; spawn enemy déterministe; IA respecte `maxSpeed`; hit enemy force `vz < 0`; TTL/hit désactive; bot-progress/no-coast avec features activées.