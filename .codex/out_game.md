**Findings**

- **HAUTE** — [core/game.gd:281](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:281), [core/ball.gd:27](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/ball.gd:27)  
  `_launch_speed()` n’est jamais borné à `MAX_VZ`. À haut stage, le multiplicateur `+1% / 10 stages` peut dépasser `3400`, puis `Ball.launch()` accepte la vitesse telle quelle.  
  **Correction :** retourner `minf(C.MAX_VZ, computed_speed)` et ajouter une normalisation centrale après chaque mutation de vitesse.

- **HAUTE** — [core/game.gd:254](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:254), [core/game.gd:268](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:268), [core/game.gd:825](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:825)  
  Le mode 2 joueurs ne capture/restaure pas plusieurs états transitoires : `_blockT`, `_bossStuckT`, `_brickStuckT`, `_electricCd`, `hitStopT`, `glueHoldT`, `_pendingLaunch`, `lastLoot`. Ces états peuvent fuiter d’un joueur vers l’autre.  
  **Correction :** inclure ces champs dans `_capture/_restore` ou les réinitialiser explicitement au switch joueur.

- **HAUTE** — [core/game.gd:5](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:5), [core/game.gd:762](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:762), [core/game.gd:142](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:142)  
  Le fichier déclare lui-même que la longue durée n’est pas bit-exacte, et la simulation utilise `sqrt`, `sin/cos` et des flottants de gameplay. C’est incompatible avec un objectif golden bit-exact multi-plateforme.  
  **Correction :** choisir clairement le contrat : propriétés seulement, ou bien LUT/fixed-point/ticks entiers pour toute logique de gameplay.

- **MOYENNE** — [core/game.gd:558](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:558), [core/game.gd:616](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:616), [core/ball.gd:36](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/ball.gd:36)  
  Les collisions gate/obstacle détectent bien le croisement en `z`, mais testent `x/y` à la position finale du substep, pas au plan d’impact. À haute vitesse latérale ou porte mobile, cela produit des faux passages/rebonds aux bords.  
  **Correction :** calculer `alpha = (plane_z - prevZ) / (z - prevZ)`, interpoler `x/y`, et évaluer la porte au temps d’impact.

- **MOYENNE** — [core/game.gd:364](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:364), [core/game.gd:653](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:653)  
  Le hit-stop n’arrête pas les substeps déjà accumulés dans la frame courante. Un boss tué au premier substep peut laisser tourner plusieurs substeps avant le gel effectif.  
  **Correction :** sortir de la boucle fixe dès que `hitStopT > 0`.

- **MOYENNE** — [core/game.gd:750](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:750)  
  `_spawn_multi()` ajoute `cos/sin * 200` sans re-clamper `vx/vy`. Des multi successifs peuvent dépasser `MAX_SIDE_V`, cassant l’invariant de bornage.  
  **Correction :** `nb.vx = clampf(..., -C.MAX_SIDE_V, C.MAX_SIDE_V)` idem `vy`, et borner `vz`.

- **MOYENNE** — [core/game.gd:804](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:804)  
  L’aide à la visée cible `holeX/holeY` bruts, pas `Level.gate_gap()`. Pour `slide/iris/grow`, elle vise une ouverture différente de celle utilisée par la collision.  
  **Correction :** viser le gap effectif, idéalement prédit au temps d’arrivée.

- **MOYENNE** — [core/game.gd:565](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:565), [core/game.gd:627](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:627), [core/paddle.gd:29](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/paddle.gd:29)  
  La physique reste AABB rectangulaire alors que le rendu expose `holeShape`, `oshape` et morph paddle. C’est un couplage caché rendu/sim, visible dès qu’une forme non-rectangle est censée être jouable.  
  **Correction :** déplacer les primitives de collision shape-aware dans `core/`.

- **MOYENNE** — [core/game.gd:455](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:455)  
  Un boss peut être cassé en maintenant simplement l’avance 6 secondes au cap, avec score attribué, sans hit de balle.  
  **Correction :** transformer cette soupape en déblocage sans score, ou exiger une condition de vrai blocage.

- **MOYENNE** — [core/game.gd:513](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:513), [core/game.gd:430](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:430)  
  Le déblocage d’un mur normal supprime toutes les balles libres puis peut déclencher une perte de vie immédiate. C’est brutal et peu lisible comme invariant.  
  **Correction :** marquer le gate cleared et servir une balle contrôlée, ou ne pas supprimer les balles libres.

- **MOYENNE** — [core/game.gd:302](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:302), [core/game.gd:341](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:341)  
  Plusieurs timers gameplay décrémentent au `dt` externe, pas au tick fixe. À frame pacing différent, les frontières de bonus/timeout peuvent diverger.  
  **Correction :** décrémenter `stageTime`, TTLs et hit-stop en ticks fixes ou en compteurs entiers.

- **BASSE** — [core/game.gd:443](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:443)  
  `throttle` n’est pas borné côté core. Un adaptateur ou replay invalide peut faire sauter `playerZ` trop loin et compresser les transitions de stage.  
  **Correction :** `throttle = clampf(throttle, 0.0, C.FAST_FACTOR)` dans `_advance_forward`.

- **BASSE** — [core/game.gd:639](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:639), [core/game.gd:664](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:664)  
  Les drops d’obstacles mobiles utilisent `o["x"]/o["y"]`, pas le centre animé calculé pour la collision.  
  **Correction :** générer le power-up à `c["x"]/c["y"]`.

- **BASSE** — [core/game.gd:583](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:583)  
  `_apply_magnets()` divise par `m["zr"]` sans garde. La génération actuelle évite zéro, mais le core n’est pas défensif.  
  **Correction :** ignorer l’aimant si `zr <= EPS`.

**Top 5 Avant Reprise Dev**

1. Borner toutes les vitesses de balle, surtout `_launch_speed()` et `_spawn_multi()`.
2. Rendre les collisions continues au plan d’impact avec interpolation `x/y/time`.
3. Trancher le contrat déterministe : bit-exact réel ou garde-fous par propriétés.
4. Corriger les snapshots 2 joueurs et les resets `start/continue/life loss`.
5. Revoir les soupapes `advance-gate`/boss pour éviter score gratuit, suppression de balles et états opaques.