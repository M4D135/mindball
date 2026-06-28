**1. Math De Projection**

Référence exacte: [projection.gd:14](/Users/david/Projets/RICOCHEY_PACK/source/godot/render/projection.gd:14), [constants.gd:12](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/constants.gd:12).

```gdscript
persp = FOCAL / (FOCAL + max(zr, 0.0)) # FOCAL = 600
scale = persp * vt.view
sx = vt.cx + x * scale
sy = vt.cy + y * scale
```

Donc le point de fuite est toujours `(vt.cx, vt.cy)`. Quand `zr -> inf`, `scale -> 0`, tous les points convergent vers ce centre. `x` positif va à droite, `y` positif va vers le bas écran.

`compute_viewport()` définit la fenêtre de rendu utile entre deux bandes HUD de `72 px`: [main.gd:91](/Users/david/Projets/RICOCHEY_PACK/source/godot/main.gd:91), [projection.gd:19](/Users/david/Projets/RICOCHEY_PACK/source/godot/render/projection.gd:19).

```gdscript
availW = w
availH = max(1, h - hudTop - hudBot)
cx = w / 2
cy = hudTop + availH / 2
view = max(availW / (2 * HALF_W), availH / (2 * HALF_H))
rhw = availW / (2 * view)
rhh = availH / (2 * view)
```

En portrait, `view` est plafonné pour ne pas rogner les ouvertures de référence:

```gdscript
view = min(view, min(availW / (2 * 214), availH / (2 * 320)))
```

La frame visible est donc élastique: les quads de tunnel utilisent `±vt.rhw / ±vt.rhh`, pas toujours `±C.HALF_W / ±C.HALF_H` [main.gd:261](/Users/david/Projets/RICOCHEY_PACK/source/godot/main.gd:261). Le core garde ses limites physiques `HALF_W/H`, mais le rendu étend le décor pour couvrir l’écran.

Pour reproduire en vraie 3D avec caméra Godot regardant `-Z`:

```text
objet 3D = (x*S, -y*S, -zr*S)
camera  = (0, 0, FOCAL*S), regarde -Z
distance camera->objet = (FOCAL + zr) * S
```

Focale écran à obtenir:

```text
f_px = FOCAL * vt.view
fov_y = 2 * atan(availH / (2 * FOCAL * vt.view))
```

Utiliser idéalement un viewport 3D limité à la bande utile `hudTop..h-hudBot`, ou recalculer la projection caméra à chaque resize.

**2. Palette Et Look**

Palette effective actuelle: `_cycle_color()` change tous les 4 stages, via HSV `h = fmod(block * 0.137 + 0.58, 1.0)`, base `s=.62 v=.78`, accent `s=.45 v=1` [main.gd:223](/Users/david/Projets/RICOCHEY_PACK/source/godot/main.gd:223). Les palettes synthwave 12 couleurs existent aussi dans `C.THEMES/ACCENTS` [constants.gd:39](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/constants.gd:39), mais le tunnel principal utilise le cycle HSV, pas `_theme_color()`.

Look tunnel: 4 parois pleines avec ombrage par profondeur, cap lointain sombre, jonctions blanches tous les `220` unités, arêtes longitudinales blanches [main.gd:269](/Users/david/Projets/RICOCHEY_PACK/source/godot/main.gd:269). Les murs/gates sont des dalles opaques/translucides percées d’un trou noir rectangulaire avec liseré blanc [main.gd:410](/Users/david/Projets/RICOCHEY_PACK/source/godot/main.gd:410).

Sols thémés: `disco`, `ice`, `casino`, `inferno`, `storm`, `void`, tous animés par `playerZ` et `time` [floors.gd:220](/Users/david/Projets/RICOCHEY_PACK/source/godot/render/floors.gd:220). Disco/casino = damiers colorés, ice = scintillement froid, inferno = lave + braises, storm = grille + flash éclair, void = assombrissement + étoiles.

FX/juice: bloom global HDR 2D [main.gd:63](/Users/david/Projets/RICOCHEY_PACK/source/godot/main.gd:63), squash/stretch de raquette après `paddle/perfect` [main.gd:357](/Users/david/Projets/RICOCHEY_PACK/source/godot/main.gd:357), hit-stop lu depuis le core [fx.gd:75](/Users/david/Projets/RICOCHEY_PACK/source/godot/render/fx.gd:75), screen-shake appliqué au monde seulement [main.gd:315](/Users/david/Projets/RICOCHEY_PACK/source/godot/main.gd:315), speed-lines/zip [fx.gd:370](/Users/david/Projets/RICOCHEY_PACK/source/godot/render/fx.gd:370), particules/rings/popups [fx.gd:127](/Users/david/Projets/RICOCHEY_PACK/source/godot/render/fx.gd:127), vignette combo [fx.gd:403](/Users/david/Projets/RICOCHEY_PACK/source/godot/render/fx.gd:403), boost hyperspace radial [main.gd:511](/Users/david/Projets/RICOCHEY_PACK/source/godot/main.gd:511). Attention: la traînée de balle existe mais est désactivée [fx.gd:94](/Users/david/Projets/RICOCHEY_PACK/source/godot/render/fx.gd:94).

**3. Couplages Core / Render**

`main.gd` lit le core après `game.step(dt, inp)` [main.gd:93](/Users/david/Projets/RICOCHEY_PACK/source/godot/main.gd:93). Données consommées: `events`, `playerZ`, `gates`, `obstacles`, `powerups`, `magnets`, `balls`, `paddle`, `status`, `score`, `lives`, `combo`, timers d’effets, `boostFx`, `fogT`, `shape_morph()`, `light_mode()`, `passage_theme()`.

Le contrat spatial est simple: tout est en `z` absolu côté core, le rendu calcule `zr = item.z - playerZ` [main.gd:323](/Users/david/Projets/RICOCHEY_PACK/source/godot/main.gd:323). Les collisions restent core: gates [game.gd:558](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:558), obstacles [game.gd:616](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:616), powerups [game.gd:701](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:701), aimants [game.gd:578](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:578).

À garder tel quel: `core/*`, génération déterministe `Level`, input normalisé, progression/storage, audio events, règles de collision, `gate_gap()`, `obstacle_center()`, `obstacle_active()` [level.gd:78](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/level.gd:78).

À réécrire en 3D: `render/projection.gd` devient calibration caméra, `_draw()` devient update de scene graph, `floors/obstacles/fx` deviennent meshes, billboards, particles, lines, CanvasLayer HUD. `main.tscn` est actuellement un simple `Node2D` [main.tscn:5](/Users/david/Projets/RICOCHEY_PACK/source/godot/main.tscn:5).

Purement cosmétique: shell, sols, couleur, bloom, squash, speed-lines, particules, popups, vignette, boost, chrome ball. Logique: positions, vitesses, collisions, activation/clignotement, `broken/taken/cleared`, score, vies, timers powerups.

**4. Plan 2D Vers 3D Forward Mobile / Metal**

Créer une scène `Node3D` avec `Camera3D`, `WorldEnvironment`, un root `Corridor3D`, un root `Items3D`, un `CanvasLayer` HUD/FX 2D. Garder le `Game` et l’input dans un contrôleur.

Caméra: position `(0,0,600*S)`, look `-Z`, FOV recalculé depuis `vt.view`. Les objets prennent `(x*S, -y*S, -zr*S)`.

Tunnel: 4 quads longs jusqu’à `DRAW_DISTANCE=3400` [constants.gd:14](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/constants.gd:14), dimensions visuelles `vt.rhw/rhh`, matériaux `unshaded + vertex colors + emission`. Anneaux blancs tous les `220`, lignes d’arêtes en `ImmediateMesh` ou petits prismes.

Gates: un plan à `Z=-zr*S`, 4 quads autour du trou, trou noir par quad noir légèrement derrière ou absence contrôlée + fond sombre, liseré blanc en lignes 3D. Reprendre le snapping vers `vt.rhw/rhh` [main.gd:420](/Users/david/Projets/RICOCHEY_PACK/source/godot/main.gd:420).

Obstacles: quads/meshes plats face caméra pour briques, guillotines, corners; torus/anneaux pour bumpers; lignes jitter pour electric; boss en vrai wireframe 3D en réutilisant ses offsets `dx,dy,dz` [obstacles.gd:286](/Users/david/Projets/RICOCHEY_PACK/source/godot/render/obstacles.gd:286). Powerups = cube/tetra/octa wireframe rotatif. Magnets = bobines sur parois + arcs de champ.

Balle: `SphereMesh` rayon `BALL_R*S`, matériau chrome mobile cheap: shader unshaded/matcap avec reflet bas couleur thème, reflet haut accent, highlight blanc. Raquette: cadre/shape dans le plan `zr=0`, fill alpha + contour emissif, squash/stretch sur scale X/Y.

Fog/profondeur: ne pas compter sur le fog physique seul. Garder les facteurs `fade = (1 - zr/DRAW_DISTANCE)^2` et `fogA = clamp((DRAW_DISTANCE-zr)/(DRAW_DISTANCE*.42),0,1)` pour alpha/couleur [main.gd:254](/Users/david/Projets/RICOCHEY_PACK/source/godot/main.gd:254).

**Risques**

- Haute, [projection.gd:15](/Users/david/Projets/RICOCHEY_PACK/source/godot/render/projection.gd:15): caméra placée au mauvais endroit. Il faut une caméra reculée de `FOCAL`, sinon le plan joueur `zr=0` ne matche pas `scale=view`.
- Haute, [main.gd:91](/Users/david/Projets/RICOCHEY_PACK/source/godot/main.gd:91): `view/rhw/rhh` changent au resize/orientation; FOV et meshes de frame doivent être reconstruits.
- Haute, [main.gd:414](/Users/david/Projets/RICOCHEY_PACK/source/godot/main.gd:414): les murs visuels utilisent la frame visible, pas seulement les dimensions core.
- Haute, [obstacles.gd:50](/Users/david/Projets/RICOCHEY_PACK/source/godot/render/obstacles.gd:50): `_proj_snap()` étend les obstacles collés au bord; omission = coutures visibles.
- Moyenne, [game.gd:305](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:305): `events` est vidé à chaque `step`; les FX/audio doivent l’ingérer dans la même frame.
- Moyenne, [main.gd:223](/Users/david/Projets/RICOCHEY_PACK/source/godot/main.gd:223): ne pas remplacer par erreur le cycle HSV effectif par `C.THEMES`.
- Moyenne, [level.gd:507](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/level.gd:507): `holeShape` est généré mais les gates 2D restent rectangulaires; l’implémenter en 3D changerait la référence.
- Basse, [fx.gd:94](/Users/david/Projets/RICOCHEY_PACK/source/godot/render/fx.gd:94): la trail de balle est désactivée; la remettre peut coûter cher en overdraw mobile et diverger visuellement.

**Top 5 Pièges Du Portage**

1. Confondre `zr` avec une profondeur caméra brute: la vraie distance caméra est `FOCAL + zr`.
2. Utiliser `C.HALF_W/H` pour tout le décor au lieu de `vt.rhw/rhh`.
3. Oublier que l’axe écran `y` descend: en 3D Godot, mapper `Y = -y*S`.
4. Refaire les collisions en 3D: elles doivent rester dans le core.
5. Traiter le bloom/fog comme éclairage réaliste: le look référence est surtout `unshaded`, vertex color, alpha, emission et post-glow.