**Findings**

1. **HAUTE** — [level.gd](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/level.gd:97) + [constants.gd](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/constants.gd:15)  
   Les gates animées restent franchissables pour la **balle** (`BALL_R=26`), mais pas pour la **raquette** (`PADDLE_W/H=270/210`). Exemple critique : `grow` réduit les deux axes à 50 %, avec un minimum effectif d’environ `106x95` en fin de progression. `iris` descend à `120` ou `110.4` sur l’axe animé. Les `hole` statiques tardifs peuvent être `179.2x150.4`.  
   Correction : définir explicitement la contrainte cible : `BALL_R` ou `PADDLE_W/H`. Si la future grille “multi-cartes” doit garantir un passage taille raquette, il faut dimensionner les trous sur le **minimum animé**, pas sur la taille nominale.

2. **HAUTE** — [level.gd](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/level.gd:455) + [level.gd](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/level.gd:66)  
   Les boss walls et brick walls sont volontairement des murs fermés (`holeW=2`, `holeH=2`, `opaque=true`). Avec `BALL_R=26`, `gate_gap` donne `hw=1`, donc passage impossible tant que le boss ou 45 % du mur de briques n’est pas détruit. Ce n’est pas une ouverture franchissable, c’est un verrou de gameplay.  
   Correction : pour la feature multi-cartes, classer ces murs comme `blocking_until_condition`, pas comme gates à trou garanti.

3. **HAUTE** — [level.gd](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/level.gd:310)  
   Les “grappes de densité” ajoutent des gates à `anchor.z + 520` sans vérification d’espacement ni intersection d’ouvertures. Le scan théorique montre des quasi-superpositions possibles : stage 49, deux gates à `0.1` unité d’écart ; stage 121, `0.5`; stage 133, `0.7`. Deux murs presque coplanaires exigent l’intersection des deux trous, mais le générateur ne la valide pas.  
   Correction : après toutes les injections, trier puis fusionner/déplacer/supprimer les gates dont `dz < minGateSpacing`, ou valider l’intersection passable.

4. **HAUTE** — [level.gd](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/level.gd:419)  
   Les stages défi injectent des gates/obstacles après le nettoyage des obstacles proches des gates. Les gauntlets peuvent tomber très près de gates normales : stage 16, `20.7` unités ; stage 4, `41.0`. Même problème : aucune garantie d’intersection ni de trajectoire faisable.  
   Correction : déplacer la passe “clear/deconflict” après toutes les injections : normal, clusters, challenge, boss, passage thématique.

5. **MOYENNE** — [level.gd](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/level.gd:460) + [level.gd](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/level.gd:512)  
   Les gates sont triées avant l’injection des passages thématiques. Le thème `disco` appelle `_add_brick_wall()` après le tri, donc sa gate est hors ordre `z`. Exemple visible dans la ref stage 5 : gate brick à `64900` listée après des gates à `70150`.  
   Correction : effectuer le tri final tout à la fin de `gen_chunk`, après `passage_theme_of`.

6. **MOYENNE** — [constants.gd](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/constants.gd:52) + [level.gd](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/level.gd:174)  
   `gen_chunk(s, seed)` dépend implicitement de `C.HALF_W/H`, qui sont mutables via `set_world_mode`. Donc la génération n’est pas purement fonction de `(stageIndex, seed)`. Elle est déterministe seulement pour un mode monde donné.  
   Correction : rendre le mode monde explicite dans la génération, ou générer en coordonnées canoniques fixes puis adapter au rendu.

7. **MOYENNE** — [tests/genref.ts](/Users/david/Projets/RICOCHEY_PACK/source/godot/tests/genref.ts:36)  
   Les golden tests ne couvrent pas tous les passages thématiques : `ice`, `casino`, `inferno`, `storm`, `void` sont peu ou pas exercés comme branches signature. Les champs `brickWall`, `brickTotal`, `wallGroup` ne sont pas fingerprintés non plus.  
   Correction : ajouter des cas stages 15/25/35/45/55 et inclure les champs de verrouillage dans l’empreinte.

8. **BASSE** — [level.gd](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/level.gd:502)  
   `holeShape` morph est appliqué aux gates, mais collision et rendu de gate restent rectangulaires. Aujourd’hui c’est sans effet sur la jouabilité ; demain, si les formes deviennent physiques, les garanties actuelles seront invalides.  
   Correction : soit documenter `holeShape` comme pure donnée visuelle inactive, soit intégrer la forme dans le test de passage et recalculer les minima.

**Verdict**

Non : la génération ne garantit pas “chaque mur a toujours une ouverture franchissable” au sens fort. Elle garantit seulement que les gates normales ont un trou suffisant pour la **balle**, hors boss/brick locks. Elle ne garantit pas le passage taille raquette, ni l’intersection de trous pour des murs très proches, ni un chemin ouvert pour une future grille multi-cartes.

**TOP 5**

1. Trous animés trop petits pour `PADDLE_W/H`.
2. Boss/brick walls fermés par design.
3. Gates quasi superposées sans validation d’intersection.
4. Injections challenge/thème après les passes de nettoyage.
5. `gen_chunk(s, seed)` dépend d’un état global mutable (`HALF_W/H`).