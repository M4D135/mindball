**Synthèse**
La vérité côté Godot: `run-tests.sh` lance **8 fichiers `tests/test_*.gd`**, pas 27. Le dossier `tests/` contient **13 fichiers utiles**: 8 tests, 1 outil de capture, 2 golden JSON, 2 générateurs TS. Il contient aussi 10 `.uid` et 2 fichiers AppleDouble `._*`.

Le total d’assertions entièrement dénombrables est **19 346 checks hors `test_game.gd`**, plus `test_game.gd` qui ajoute **3 verdicts scénario** et des checks de bornage à chaque frame, non comptés par le harnais. Minimum concret: **19 349 checks + bornage dynamique**.

**Inventaire**
| Fichier | Exécuté par `run-tests.sh` ? | Checks | Couverture |
|---|---:|---:|---|
| `test_rng.gd` | oui | 12 | `hash_seed` sur 4 seeds + 8 sorties RNG, `tests/test_rng.gd:10` |
| `test_constants.gd` | oui | 7 | constantes, budgets, portrait/paysage, palettes, `tests/test_constants.gd:6` |
| `test_level.gd` | oui | 18 952 | 58 chunks, 18 894 valeurs numériques + tailles d’empreinte, `tests/test_level.gd:60` |
| `test_game.gd` | oui | 3 + dynamique | bot atteint stage 8 sur 2 seeds, no-coast stage ≤ 7, bornage balles, `tests/test_game.gd:33` |
| `test_stagecode.gd` | oui | 39 | 18 encode, 18 roundtrip, 3 invalides, `tests/test_stagecode.gd:22` |
| `test_progression.gd` | oui | 295 runtime | défaut, corruption, roundtrip, XP, run rewards, shop, `tests/test_progression.gd:19` |
| `test_storage.gd` | oui | 41 | save/load isolé, absence, corruption, clear, `tests/test_storage.gd:32` |
| `test_audio.gd` | oui | 0 assertions | 137 appels no-crash `play`/`play_event`, qualité non testée, `tests/test_audio.gd:1` |
| `shot.gd` | non | 0 | capture visuelle manuelle hors runner, `tests/shot.gd:1` |

`run-tests.sh` lance uniquement `tests/test_*.gd`, donc 8 scripts: `source/godot/run-tests.sh:14`.

**Golden Bit-Exact**
Le golden `level_ref.json` contient **58 cas**: 2 seeds × 29 stages. Il contient actuellement **18 894 nombres**, avec totaux couverts: **944 gates**, **272 obstacles**, **98 powerups**, **15 magnets**.

Le mécanisme:
`tests/genref.ts` importe le vrai `genChunk/hashSeed` TS, `tests/genref.ts:9`, calcule une empreinte plate, `tests/genref.ts:20`, sur les seeds/stages, `tests/genref.ts:35`. `test_level.gd::_fp` doit encoder exactement le même ordre: counts, gates, obstacles, powerups, magnets, `tests/test_level.gd:29`.

Mapping actuel:
`BK`, `OK`, `PK` sont textuellement synchronisés entre `genref.ts:11` et `test_level.gd:9`. Mais c’est manuel: pas de source unique, pas de test anti-drift, et `PK.find/indexOf` encode un type inconnu en `-1`, donc un nouveau power-up peut être invisibilisé si le mapping n’est pas mis à jour.

Finding — **HAUTE** — Le générateur TS n’est pas régénérable dans ce pack: il référence `../../web/src/core/level.ts`, `tests/genref.ts:9`, mais aucun `source/web` n’est présent. Le PLAN dit pourtant que `../web/src/` est la source de vérité, `source/godot/PLAN.md:3`.

Finding — **MOYENNE** — Le test s’annonce “bit-exact”, mais compare avec tolérance `1e-4`, `tests/test_level.gd:74`. C’est un golden numérique fort, pas du bit-exact strict.

Finding — **MOYENNE** — Le PLAN est obsolète: il annonce **11 502 valeurs**, `source/godot/PLAN.md:23`, alors que le golden actuel en contient **18 894**. Il annonce aussi 8/8 et 8/16, `source/godot/PLAN.md:57` et `source/godot/PLAN.md:68`; vrai pour les 8 scripts Godot, pas pour “16 garde-fous” complets.

**Trous De Couverture**
Finding — **HAUTE** — Pas de trajectoires longues bit-exactes. `test_game.gd` dit explicitement “pas de bit-exact sur longue durée”, `tests/test_game.gd:1`, et `core/game.gd` répète que seuls des garde-fous structurels sont testés, `core/game.gd:5`.

Finding — **HAUTE** — Rendu non testé automatiquement. `shot.gd` est manuel et “hors run-tests”, `tests/shot.gd:1`; le runner ne prend que `test_*.gd`, `run-tests.sh:14`.

Finding — **HAUTE** — Collisions fines non isolées: gates, obstacles, boss, briques, électrique sont dans `core/game.gd:558` et `core/game.gd:616`, mais `test_game.gd` ne vérifie que navigation bot/no-coast, `tests/test_game.gd:83`.

Finding — **HAUTE** — Power-ups, boss, aimants, multi-balle ne sont pas validés par assertions ciblées. Le code existe dans `core/game.gd:701`, `core/game.gd:750`, `core/game.gd:578`, mais aucun test dédié.

Finding — **MOYENNE** — `test_stagecode.gd` teste un code altéré seulement contre le même index, pas forcément contre tout décodage valide, `tests/test_stagecode.gd:51`.

**Extension Pour Parité 2D<->3D**
1. Ajouter un **golden de trace core**: seed, frame, inputs, `playerZ`, `stage`, `score`, `lives`, balles `(x,y,z,vx,vy,vz)`, paddle, événements. Comparer en fixed-point.
2. Ajouter des **replays d’inputs déterministes**: bot, passif, joueur scripté, boss, aimants, multi-balle, power-ups.
3. Ajouter des **fixtures collision unitaires**: une gate, un obstacle, une brique, un boss, une bobine, positions connues, résultat exact.
4. Ajouter un **golden rendu**: états core figés → screenshot 2D/3D ou positions écran attendues, avec tolérance pixel/perceptuelle.
5. Rendre le générateur vérifiable en CI: restaurer `source/web` ou figer un générateur Godot officiel, puis régénérer dans un dossier temporaire et comparer au JSON commité.

**Top 5 Prioritaire**
1. Golden trace frame-by-frame du core sur seeds/replays.
2. Tests unitaires collisions/power-ups/boss/aimants/multiball.
3. Réparer la chaîne de régénération golden TS ou désigner Godot comme source unique.
4. Intégrer `shot.gd` en test visuel automatisé.
5. Remplacer les mappings manuels par un schéma partagé + fail sur kind inconnu.