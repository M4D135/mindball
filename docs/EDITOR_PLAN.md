# PLAN DIRECTEUR — Éditeur RICOCHEY
*Directeur produit+technique · 2026-07-02 · pour arbitrage phase par phase*

---

## VISION (5 lignes)

L'éditeur est **l'atelier où David sculpte les 50 niveaux en jouant** : chaque idée se pose en un tap, se teste en deux secondes sans rien perdre, et se corrige en voyant où la balle est vraiment passée.
Il transforme le travail répétitif en vocabulaire : un motif réussi une fois se réutilise partout, un niveau validé porte son badge et son temps cible.
Il ne touche JAMAIS au cœur déterministe : tout vit dans le pack JSON et l'UI, `gen_chunk` et les goldens restent gelés.
Le juge de paix est une seule métrique : **le nombre d'actions entre « j'ai une idée » et « je l'ai vue fonctionner »** — aujourd'hui ~15, cible ~3.
Fin de partie : 50 niveaux faits main, testés, validés, cohérents visuellement, produits sans marathon.

---

## PHASE 1 — La boucle qui décide de tout : tester sans rien perdre

*C'est le facteur n°1 (leçon Mario Maker). Aujourd'hui `_test_level()` détruit le contexte : ~18 s perdues par test, ×10 tests par niveau, ×50 niveaux = ~2h30 de pur gaspillage sur la campagne. Tout le reste du plan rapporte moins tant que cette boucle n'est pas réglée.*

### 1.1 Play contextuel + restauration totale du contexte
- **Bénéfice** : test = 2 taps au lieu de ~6 taps + 15 s de re-mise en place. La friction n°1 disparaît.
- **Esquisse** : dans `level_editor.gd:1526` (`_test_level`), avant `_set_active(false)`, snapshoter un dictionnaire `_edit_context` {z caméra, `_tool`, `_sel` (level/kind/id), trou sélectionné, onglet menu}. Le play (`level_editor.gd:657`) lance déjà `game.start_game(1, float(_level) * C.STAGE_SPAN)` — garder ce chemin mais ajouter un mode `test_from_editor := true` ; à la mort ou au franchissement du niveau, `game` rappelle `editor.resume_from_test(z_impact)` qui rouvre l'éditeur (`_set_active(true)`) et restaure `_edit_context`, caméra placée sur `z_impact`, obstacle fautif surligné 1 s (réutiliser le quad de `_draw_selection()` editor3d.gd:536 en rouge).
- **Risque golden/déterminisme** : nul si le flag `test_from_editor` ne vit que dans le flux éditeur→game→éditeur (aucune branche dans le tick de jeu normal). Interdit : modifier la physique en mode test dans `core/`.
- **Vérif** : `./run-tests.sh` intact (golden TS gelé) ; sur iPad réel : éditer → play → mourir → constater z/outil/sélection identiques (règle « tester avant d'affirmer » : computer-use ou --shot, pas headless seul).

### 1.2 « Play d'ici » (test de section) avec verdict Passé/Raté
- **Bénéfice** : c'est LA boucle du Parcours 4 — itérer une section = 3-4 actions / ~15 s au lieu de rejouer le niveau entier. 5 itérations < 2 min.
- **Esquisse** : long-press sur le bouton play (`_icon_button` level_editor.gd:612 sait déjà gérer les styles ; ajouter détection hold comme `_hold_button:722`) → menu 3 choix : *d'ici / début du niveau / campagne*. « D'ici » = `start_game` avec z de spawn = plan de construction − ~2 s de vol (constante dérivée de la vitesse balle, lue dans `constants.gd`). Balle en mode traversant (pas de game-over : rebond fantôme + toast « Raté » sur le mur fautif) ; dès que la balle dépasse la zone de +N unités, toast « Passé » + retour auto via 1.1. Geste bonus : double-tap 2 doigts dans `handle_touch()` (editor3d.gd:125, le multitouch y est déjà géré) = même action sans viser un bouton.
- **Risque** : moyen — le spawn à z arbitraire doit passer par l'API existante de `game.gd` (comme le fait déjà `start_game(1, offset)`), jamais par un hack du tick. Le mode traversant est un flag de la session de test uniquement.
- **Vérif** : `tests/qa_demo_editor.gd` étendu : lancer un test-section headless sur un pack fixture et vérifier que le verdict Passé/Raté correspond à la géométrie ; goldens intacts.

### 1.3 Lint de passabilité en continu
- **Bénéfice** : supprime la catégorie entière « aller-retour test pour découvrir un trou trop petit » (BALL_R=40). Une erreur visible = un test économisé, des dizaines de fois sur 50 niveaux.
- **Esquisse** : `_draw_passage()` (editor3d.gd:639) calcule déjà l'aperçu de passage. À chaque `_commit()` (editor3d.gd:669) / `_refresh_all`, pour chaque gate du niveau courant : si aucune ouverture n'admet un disque de rayon BALL_R (test rect-vs-disque sur les holes normalisés par `_normalize_hole` editor_level.gd:166), teindre le mur en rouge pulsé + petit badge sur la ligne correspondante de l'outliner (`_rebuild_entity_list` level_editor.gd:876). Pur calcul de lecture sur le pack.
- **Risque** : nul — render/UI only, même politique que les 13 effets 3D (render-only).
- **Vérif** : test unitaire GDScript sur la fonction de lint (mur plein → rouge ; trou 79 px → rouge ; trou 81 px → OK) ajouté à `run-tests.sh`.

### 1.4 Statut par niveau : brouillon / testé / validé (+ badge bot)
- **Bénéfice** : la campagne devient pilotable — David sait en un regard ce qui reste à faire ; garantit qu'aucun niveau cassé ne part en prod (clear-check Mario Maker).
- **Esquisse** : clé `status` par niveau dans le pack (`default_level` editor_level.gd:29 + `normalize_level:63` — tolérer/normaliser la clé, elle est **ignorée** par `level_to_chunk:83` donc invisible du cœur). Passage auto : toute édition → `brouillon` ; retour de test 1.1 avec succès → `testé` ; un run complet gagné depuis l'entrée du niveau → `validé` (le hook de fin de test existe grâce à 1.1). Badge « bot-clearable » : brancher le harnais `tests/qa_sweep.gd` (bot honnête) sur un niveau du pack, résultat stocké à côté. Affichage : pastille colorée dans l'ItemList (`_build_levels_tab` level_editor.gd:804).
- **Risque** : faible — attention unique : `level_to_chunk` ne doit PAS voir la clé ; les tests `test_editor_level.gd`/`test_editor_build.gd` le verrouillent.
- **Vérif** : round-trip export/import JSON conserve `status` ; `test_editor_level.gd` étendu ; chunk produit bit-identique avec/sans la clé.

---

## PHASE 2 — Produire en masse : multi-sélection, motifs, peinture

*Le multiplicateur pour « 50 niveaux à la main » (leçon Trackmania/LBP). Aujourd'hui : dupliquer un motif de 6 cubes dans 3 niveaux ≈ 60+ actions ; cible ≈ 13.*

### 2.1 Multi-sélection (drag-rectangle + tap additif) — PRÉREQUIS de toute la phase
- **Bénéfice** : débloque motifs, déplacement de groupe, « appliquer aux similaires » (Phase 4). Sans elle, tout le reste est impossible.
- **Esquisse** : remplacer `_sel` unique (`set_selection` level_editor.gd:310) par un tableau `_sels: Array[Dictionary]` avec compat : `selected_entity()` renvoie le premier. En 3D : outil Sélection + drag sur zone vide = rectangle écran, collecte via la même projection que `_consider()` (editor3d.gd:469) ; tap sur un objet avec sélection existante + mode « ajouter » (petit toggle dans la barre du bas, `_build_bottom_bar` level_editor.gd:661) = union. `_draw_selection()` (editor3d.gd:536) boucle sur `_sels`. Déplacement de groupe : `move_selected_world` (level_editor.gd:465) applique le delta à tous. L'inspecteur en multi n'affiche que les actions de groupe (Supprimer, Dupliquer, Motif, Couleur).
- **Risque** : nul côté cœur ; risque de régression UI éditeur → couvrir par `qa_demo_editor.gd`.
- **Vérif** : scénario headless : poser 5 cubes, drag-rect, déplacer le groupe, undo → état initial bit-identique dans le pack.

### 2.2 Bibliothèque de motifs (macroblocs) : « Sauver comme motif » + palette d'estampage
- **Bénéfice** : LE gain de campagne. Escalier de 6 cubes dans 3 niveaux : 13 actions au lieu de 60+. Au niveau 30, David assemble un vocabulaire au lieu de reconstruire.
- **Esquisse** : clé `library: []` au niveau du pack (`default_pack` editor_level.gd:21, `normalize_pack:46` — jamais lue par `level_to_chunk`, donc voyage gratuitement dans l'export JSON et le code presse-papier existants). « Sauver comme motif » depuis la multi-sélection 2.1 : sérialiser les entités avec x/y/z **relatifs** au min du groupe + nom. Palette = onglet à côté des outils (même mécanique que `_tool_item` level_editor.gd:567), vignette schématique dessinée (rects 2D à partir des données — pas d'emoji, conforme). Estampage : tap vignette (arme l'outil) + tap dans le couloir → instancier via le chemin de `paste_into_current` (level_editor.gd:1427) au snap `_snap_xy`/`_snap_z` (editor3d.gd:26/33). Options 1 tap : miroir X (négation x relatifs), rotation 90°, bascule cassable. Tampon = copie figée (pas de propagation : simple, prévisible, à afficher).
- **Risque** : faible — même contrat que 1.4 : clé pack ignorée du cœur. Point d'attention : `normalize_pack` doit normaliser `library` (ids régénérés à l'estampage pour éviter les collisions d'id).
- **Vérif** : round-trip export/partage-code avec `library` ; estampage puis `level_to_chunk` == construction manuelle équivalente (test dans `test_editor_build.gd`).

### 2.3 Drag-to-paint + répétition en profondeur
- **Bénéfice** : poser 10 cubes = 1 geste au lieu de 10 taps ; une herse répétée sur 5 tranches = 1 geste au lieu de 5 allers-retours de plan.
- **Esquisse** : outil Cube actif + drag (aujourd'hui le drag ne sert qu'à la sélection/déplacement, `_on_drag` editor3d.gd:356) : peindre chaque cellule de grille traversée = un `place_at` (level_editor.gd:260) par cellule, avec `push_undo_coalesced` (level_editor.gd:55, déjà là) pour que tout le trait = 1 undo. Répétition profondeur : après estampage/pose, bouton « Répéter… » dans l'inspecteur → stepper N + pas en tranches (`_snap_z`), clone le motif N fois.
- **Risque** : nul (pack only). Attention perf : un trait de 20 cellules = 1 seul `_refresh_all` en fin de geste, pas 20.
- **Vérif** : trait de N cellules → N entités snappées uniques dans le pack, 1 seul cran d'undo.

### 2.4 Duplication paramétrée + variantes par double-tap
- **Bénéfice** : « Dupliquer » actuel = 3 taps/copie avec offset X dur-codé (level_editor.gd:1452 appelle copier+coller). Cycle demi/quart/plein sans inspecteur = 2 taps économisés × des centaines de réglages.
- **Esquisse** : (a) dans l'inspecteur, remplacer le Dupliquer sec par « Dupliquer ×N » avec direction (X/Y/Z) et pas en cases — généralisation triviale de la boucle de `paste_into_current`. (b) Double-tap sur un obstacle sélectionné dans `_on_press` (editor3d.gd:226, détection du double contact au même endroit < 300 ms) = cycler la forme demi/quart/plein (champ existant du pack) ; triple option : long-press = bascule cassable. Équivalent tactile du shake-to-transform.
- **Risque** : nul. Conflit gestuel possible avec la sélection : le double-tap ne cycle QUE si l'objet est déjà sélectionné.
- **Vérif** : test manuel iPad (feel gestuel — headless insuffisant) + undo ramène la forme initiale.

---

## PHASE 3 — Piloter la campagne : navigation, recherche, fantôme

*Passer de « j'édite un niveau » à « je gère 50 niveaux ». Navigation actuelle : 7-12 taps + scroll pour changer de niveau.*

### 3.1 Bande de niveaux (strip horizontal permanent)
- **Bénéfice** : changer de niveau = 2 taps sans ouvrir le menu ni perdre l'inspecteur (vs 7-12 taps). Réordonnancement par drag long au lieu de boutons monter/descendre.
- **Esquisse** : strip horizontal scrollable en haut (sous `_build_top_bar` level_editor.gd:636) : une tuile ≥ 44 pt par niveau = numéro + pastille statut (1.4) + mini-vignette (projection 2D des gates/obstacles du pack, dessin direct — même technique que les vignettes 2.2). Tap = charger le niveau ET téléporter la caméra à son entrée (`float(i) * C.STAGE_SPAN`). Long-press + drag = réordonner (`pack["levels"]` réindexé + `push_undo`). Le tab « Niveaux » (`_build_levels_tab:804`) reste pour les actions rares (supprimer, importer). « + Niv » en bout de strip : créer + téléporter + outil Mur pré-armé (Parcours 1).
- **Risque** : nul (UI). Attention : réordonner change le z absolu de chaque niveau — c'est déjà la sémantique du pack (index × STAGE_SPAN), vérifier que `_apply_pack` re-projette bien.
- **Vérif** : réordonner 3 niveaux → export JSON conforme, `test_editor_build.gd` sur le pack réordonné, undo restaure l'ordre.

### 3.2 Outliner filtrable + tap-cycle en profondeur
- **Bénéfice** : trouver « ce loot de la section 4 » = 3 taps au lieu de 30 s de scroll ou 5 taps ratés en 3D.
- **Esquisse** : (a) `_rebuild_entity_list()` (level_editor.gd:876) : rangée de chips de filtre par kind (Murs/Cubes/Loots/Aimants) + tri Z croissant par défaut ; tap sur une ligne téléporte déjà la sélection (`_pick_entity_row:896`) — ajouter le recentrage caméra sur le z de l'entité. (b) En 3D : `_hit_test_small()` (editor3d.gd:436) garde le meilleur candidat ; conserver la liste des 3 meilleurs, et un second tap au même endroit (< 24 px) cycle vers le candidat suivant en profondeur.
- **Risque** : nul.
- **Vérif** : fixture 3 cubes alignés en Z même x/y : 3 taps successifs sélectionnent les 3 ids distincts (testable headless en injectant les events).

### 3.3 Fantôme du dernier run
- **Bénéfice** : le tuning fin devient visuel — « la balle passe à 0,2 u du coin » se VOIT, on décale en connaissance de cause. Marie l'aperçu statique (prédit) et le run réel (prouve). Économise 1-2 tests par ajustement fin.
- **Esquisse** : pendant un test lancé depuis l'éditeur (1.1/1.2), enregistrer `ball.position` chaque tick dans un Array (cœur déterministe → données légères, lecture seule). Au retour en édition, dessiner la polyline en tube translucide additif dans le couloir (même famille de meshes render-only que les 13 FX de main3d.gd ; l'infra ImmediateMesh de `_seg`/`_quad` editor3d.gd:662/665 suffit pour v1). Bouton toggle fantôme dans la barre du bas. Un seul run conservé (le dernier), purgé au changement de niveau.
- **Risque** : nul si strictement lecture — INTERDIT d'écrire quoi que ce soit dans `ball.gd`/`game.gd` hors du hook de capture côté éditeur.
- **Vérif** : `run-tests.sh` complet (le filet robustesse tick-pur détecterait une pollution du tick) ; visuel sur iPad.

### 3.4 Médailles auteur (temps cible auto)
- **Bénéfice** : zéro calibration séparée des étoiles/score cible sur 50 niveaux — le run de validation (1.4) la produit gratuitement.
- **Esquisse** : quand un run atteint le statut `validé`, stocker `author_time` (ticks, déterministe) dans le niveau (même contrat de clé que 1.4 : normalisée, ignorée de `level_to_chunk`). La progression (core/progression.gd) pourra la lire côté jeu pour les étoiles — hors périmètre éditeur, clé prête.
- **Risque** : faible (clé pack).
- **Vérif** : round-trip JSON + chunk bit-identique avec/sans clé.

---

## PHASE 4 — Cohérence visuelle : finir le chantier couleur

*Prolonge le nuancier+pipette en cours (ne re-propose pas la base). Contrainte connue : depuis le moteur couleur par position (build 54), fond+ambient sont neutres fixes — l'ambiance passe UNIQUEMENT par parois/murs/objets ; aucun outil ne doit prétendre « teinter l'ambiance ».*

### 4.1 « Appliquer aux similaires »
- **Bénéfice** : colorer 20 cubes = 4 taps au lieu de ~140. Le multiplicateur couleur.
- **Esquisse** : bouton dans la section couleur de l'inspecteur (`_add_color` zone, level_editor.gd ~1251 d'après l'audit) : copier l'override couleur de la sélection vers toutes les entités du même `kind` du niveau courant (option : de toute la campagne). Un seul `push_undo` pour l'ensemble. Fonctionne aussi depuis la multi-sélection 2.1.
- **Risque** : nul (champ couleur pack existant, `_color_str` editor_level.gd:212 déjà en place).
- **Vérif** : 20 cubes → 1 action → 20 overrides dans le JSON, 1 cran d'undo.

### 4.2 Palettes nommées par thème + récents partagés
- **Bénéfice** : 50 niveaux faits vite restent une famille visuelle, pas un arc-en-ciel. Choisir une couleur cohérente = 1 tap dans une rangée de pastilles au lieu d'un picker continu.
- **Esquisse** : le nuancier (chantier en cours, `_build_theme_tab` level_editor.gd:908) est nourri par : (a) les palettes des thèmes du jeu (constants/world_config), (b) une rangée « récents » stockée au niveau du pack (clé `recent_colors`, même contrat que 1.4). Pastilles ≥ 44 pt, application live derrière le panneau.
- **Risque** : nul.
- **Vérif** : récents persistants après export/import ; visuel iPad.

### 4.3 Preview A/B par maintien de pastille
- **Bénéfice** : comparaison avant/après gratuite, zéro undo pollué — le crime du picker qui masque la scène est déjà réglé par le nuancier, ceci règle « je ne sais plus si c'était mieux avant ».
- **Esquisse** : press sur une pastille = appliquer temporairement (rendu seul, sans toucher le pack ni l'undo) ; relâcher SUR la pastille = commit (`push_undo` + écriture pack) ; glisser hors et relâcher = annule. S'appuie sur le pipeline de rafraîchissement live du chantier nuancier.
- **Risque** : nul, mais discipline : le preview ne doit jamais écrire dans le pack (sinon faux dirty-state + statut 1.4 qui repasse en brouillon à tort).
- **Vérif** : press-glisser-annuler → pack byte-identique (hash avant/après).

### 4.4 Panneau-pilule (juger plein écran)
- **Bénéfice** : juger l'ambiance sans quitter le mode couleur, 1 tap (Parcours 3, étape 6).
- **Esquisse** : bouton réduire sur le panneau thème/inspecteur → le panneau se replie en pilule flottante 44 pt ; tap = ré-expansion à l'état exact. Généralisable à l'inspecteur (bonus pour toutes les phases).
- **Risque** : nul.
- **Vérif** : visuel iPad réel.

---

## RÈGLES TRANSVERSES (toutes phases)

1. **Contrat golden** : aucune modification de `gen_chunk`/`rng.gd`/`level.gd` côté génération ; toute nouvelle clé de pack est normalisée dans `editor_level.gd` et prouvée invisible de `level_to_chunk` par un test « chunk bit-identique avec/sans clé ». `./run-tests.sh` vert à chaque chantier (golden TS gelé, `--regen` réservé à l'étendu et jamais nécessaire ici).
2. **Tactile d'abord** : cibles ≥ 44 pt, icônes dessinées, chaque geste nouveau testé sur iPad réel (mémoire « tester avant d'affirmer » : le feel ne se valide pas en headless).
3. **Un chantier = un test** : chaque livraison ajoute son cas dans `tests/` (les scripts `test_editor_*.gd` et `qa_demo_editor.gd` sont les points d'accroche).
4. **Ordre d'exécution dans une phase** : les prérequis d'abord (1.1 avant 1.2 ; 2.1 avant tout le reste de la phase 2).

---

## TABLEAU RÉCAPITULATIF

| # | Chantier | Phase | Valeur (friction supprimée) | Effort |
|---|---|---|---|---|
| 1.1 | Play contextuel + restauration du contexte | 1 | ~15 s + 4 taps par test, ×500 tests campagne (~2h30) | M |
| 1.2 | Play d'ici + verdict Passé/Raté | 1 | boucle d'itération section : 15 actions → 3-4 | M |
| 1.3 | Lint de passabilité continu | 1 | supprime les tests « trou trop petit » (1 test/erreur) | S |
| 1.4 | Statuts brouillon/testé/validé + badge bot | 1 | campagne pilotable, zéro niveau cassé expédié | S |
| 2.1 | Multi-sélection (drag-rect + additif) | 2 | prérequis ; déplacement de groupe 1 geste vs N×3 taps | M |
| 2.2 | Bibliothèque de motifs + estampage | 2 | motif ×3 niveaux : 60+ actions → 13 ; vocabulaire cumulatif | L |
| 2.3 | Drag-to-paint + répétition profondeur | 2 | 10 cubes : 10 taps → 1 geste | M |
| 2.4 | Dupliquer ×N + variantes double-tap | 2 | 2-3 taps économisés × centaines de réglages | S |
| 3.1 | Bande de niveaux (strip + statuts + drag) | 3 | changement de niveau : 7-12 taps → 2 | M |
| 3.2 | Outliner filtrable + tap-cycle profondeur | 3 | trouver un élément : 30 s → 3 taps | S |
| 3.3 | Fantôme du dernier run | 3 | tuning fin visuel, 1-2 tests économisés par ajustement | M |
| 3.4 | Médailles auteur (temps cible auto) | 3 | calibration étoiles 50 niveaux = 0 travail | S |
| 4.1 | Appliquer aux similaires | 4 | 20 cubes colorés : 140 taps → 4 | S |
| 4.2 | Palettes nommées + récents partagés | 4 | cohérence visuelle campagne, 1 tap/couleur | S |
| 4.3 | Preview A/B par maintien | 4 | comparaison avant/après gratuite | S |
| 4.4 | Panneau-pilule | 4 | juger plein écran en 1 tap | S |

**Arbitrage recommandé** : Phase 1 en entier d'abord (elle seule change la nature de l'outil), puis 2.1+2.2 (le multiplicateur), puis piocher 3.1 dès que la navigation gêne. Les fichiers pivots sont toujours les trois mêmes : `/Users/david/Projets/RICOCHEY_PACK/source/godot/level_editor.gd`, `/Users/david/Projets/RICOCHEY_PACK/source/godot/editor3d.gd`, `/Users/david/Projets/RICOCHEY_PACK/source/godot/core/editor_level.gd` — le cœur (`core/game.gd`, `core/level.gd`) n'est touché que par les hooks lecture seule de 1.1/1.2/3.3.