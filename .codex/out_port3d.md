Aucune modification effectuée. Je me base sur le split cœur/rendu du design doc ([DESIGN_DOC.md](/Users/david/Projets/RICOCHEY_PACK/docs/DESIGN_DOC.md:18)), la projection 3D cible ([DESIGN_DOC.md](/Users/david/Projets/RICOCHEY_PACK/docs/DESIGN_DOC.md:41)), la voie iOS Godot recommandée ([IOS_3D_BUILD_GUIDE.md](/Users/david/Projets/RICOCHEY_PACK/docs/IOS_3D_BUILD_GUIDE.md:7)), et le cœur pur `Game`/constantes/projection ([game.gd](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/game.gd:1), [constants.gd](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/constants.gd:1), [projection.gd](/Users/david/Projets/RICOCHEY_PACK/source/godot/render/projection.gd:1)).

**Décision**
Je recommande **A — garder Godot 4.7, passer en renderer Mobile/Metal pour iOS, et refaire seulement le rendu en vraie 3D**.

| Option | Pour ce projet | Contre / risque |
|---|---|---|
| **A. Godot 4.7 + Forward Mobile/Metal + core GDScript** | Réutilise le cœur pur existant, déjà séparé du rendu et testé. Garde `Game.step(dt, input)`, `Level.gen_chunk`, `Level.gate_gap`, RNG et golden. Le look demandé est flat/unshaded, donc Godot suffit largement avec `Camera3D`, quads, meshes simples, shaders unshaded. Multitouch natif via `InputEventScreenTouch/Drag`. Même base exportable PC/Steam. | Il faut calibrer précisément la caméra 3D pour matcher la projection 2D. Export iOS dépend de Godot templates + Xcode + signing. Les effets desktop type SSR/SDFGI doivent rester désactivés sur Mobile. |
| **B. Swift/SwiftUI + Metal natif** | Contrôle maximal iOS/Metal, intégration Apple propre, potentiel binaire plus ciblé. Bon choix si le jeu devenait un produit Apple-only avec moteur maison. | Mauvais rendement ici : il faut porter environ 5000 lignes de cœur/logique/tests, refaire RNG bit-exact, collision, génération, audio, HUD, sauvegarde. SwiftUI n’est pas le bon support pour la boucle temps réel : il faudrait plutôt `MetalKit/MTKView`. Gros risque de divergence avec la maquette 2D. |
| **C. Unity / Unreal** | Outils 3D/iOS matures. Unity rendrait le port C# possible ; Unreal donne un rendu haut de gamme. | Réécriture du cœur obligatoire. Runtime plus lourd. Unreal est surdimensionné pour un couloir flat/unshaded façon Amiga. Unity ajoute complexité projet/licensing/build sans avantage net sur le rendu demandé. |

Conclusion : **A est la seule option qui minimise le risque de gameplay**. Le projet n’a pas besoin d’un moteur plus puissant ; il a besoin d’une projection 3D fidèle au core déterministe.

**Portage 3D Testable**
1. **Geler la référence 2D**  
   Lancer les tests core/golden avant toute 3D : génération bit-exacte, garde-fous `Game`, captures maquette. Ne pas toucher à `core/` sauf bug prouvé.

2. **Créer une vraie scène 3D Godot**  
   `Node3D` racine, `Camera3D`, `WorldEnvironment`, `CanvasLayer` HUD. La scène lit `Game` mais ne décide jamais la physique. Test : `Game.step` continue de piloter `playerZ`, `balls`, `gates`, `events`.

3. **Calibrer la caméra contre `Projection.project`**  
   Mapping cible : `(x, y, zr)` devient `(x*S, -y*S, -zr*S)`. Caméra reculée, regard vers `-Z`. La projection 2D existante devient le spec pixel : comparer coins du tunnel, anneaux à `z=0/700/1400/DRAW_DISTANCE`, centre et taille de la raquette. Test : overlay debug 2D/3D avec tolérance de quelques pixels.

4. **Couloir : 4 quads unshaded**  
   Quads plafond/sol/gauche/droite de `zr=0` à `DRAW_DISTANCE`. Sol/plafond plus foncés, parois latérales plus claires, fond sombre mais pas carré noir béant. Test visuel : capture stage 1 portrait + paysage.

5. **Anneaux blancs + arêtes**  
   Générer des cadres blancs aux multiples de `SEGMENT_LEN/RING_SPACING`, décalés par `playerZ`, plus les 4 arêtes du couloir. Test : les anneaux reculent exactement comme dans `_shell()` de `main.gd`.

6. **Murs + trou noir**  
   Pour chaque gate visible, appeler `Level.gate_gap(w, game.time)`. Construire 4 rectangles opaques autour du trou, plan noir dans l’ouverture, liseré blanc. Gérer `edge`, `iris`, `slide`, `grow` sans changer la génération. Test : snapshots déterministes sur stages couvrant statique, iris, slide, grow, boss/banner.

7. **Bille métal**  
   `SphereMesh` à la position core de la balle. Matériau métallique contrôlé, réflexion légère ou environnement simple, pas de halo. Test : rayon écran comparable à `BALL_R * Projection.scale`.

8. **Raquette cadre**  
   Cadre rectangulaire au plan joueur `zr=0`, taille `paddle.eff_hw/hh`, squash/stretch lu depuis les événements d’impact. Test : quand le core dit hit/miss, le visuel couvre exactement la même zone.

9. **Fog et palette**  
   Garder les murs/parois en **unshaded**. Fog léger par shader ou environnement, juste pour la profondeur. Couleur thème cyclée comme la maquette. Test : pas de bloom/glow qui lave les parois, fond noir lisible.

10. **iOS input/HUD/perf**  
   Reprendre le schéma tactile : 1 doigt drag relatif raquette, tap court lancer, 2 doigts avancer, 3 doigts boost. HUD en `CanvasLayer`, safe area iPhone, orientation via `C.set_world_mode(...)` puis `game.rebuild_field()`.

**Pièges iOS**
- **Templates/export** : utiliser Godot 4.7 + templates iOS de la même version. Export iOS depuis macOS/Godot Editor, pas headless/Linux. Le guide indique Xcode + projet exporté + Bundle ID `com.m4d135.ricochey`.
- **Signing** : remplacer le Team ID placeholder, activer signing automatique dans Xcode, brancher l’iPhone, faire confiance au certificat dev sur l’appareil.
- **Multitouch** : iOS natif donne les vrais touches, mais il faut garder l’index du premier doigt et bloquer la souris fantôme (`_touchMode` existe déjà côté 2D).
- **Metal Mobile** : Forward Mobile seulement sur iOS. SSR/SDFGI/reflets lourds desktop-only ; meshes dynamiques réutilisés ; matériaux unshaded ; mesurer sur vrai iPhone, pas seulement simulateur.
- **Orientation** : portrait/paysage change les dimensions monde via `set_world_mode`. Toute rotation doit recalculer viewport, caméra, HUD safe area, puis reconstruire le champ sans casser l’état joueur.

**Parité 2D**
La règle : **le rendu 3D ne devient jamais source de vérité**. Le core reste seul responsable de la génération, des collisions, du score et des événements.

Garde-fous concrets :
1. Garder `tests/level_ref.json` comme golden de génération.
2. Lancer `./run-tests.sh` avant/après chaque étape touchant au core.
3. Utiliser seed fixe `"RICOCHEY"` + stage/time fixes pour des captures 2D/3D comparables.
4. Comparer les positions écran 3D avec `Projection.project(...)` pour coins, gates, balle, raquette.
5. Ne jamais recréer `gate_gap` côté renderer : appeler la fonction existante.

**Feuille De Route**
1. Baseline : tests core + captures 2D de référence.
2. Scène `main3d` minimale : caméra calibrée, fond noir, boucle `Game.step`.
3. Tunnel 3D : 4 quads, cap fond, anneaux blancs, arêtes.
4. Gates : murs opaques, trou noir, liseré blanc, animations `iris/slide/grow`.
5. Entités : bille métal, raquette cadre, squash/stretch.
6. Profondeur : fog léger, palette cyclée, matériaux unshaded.
7. HUD + input iOS natif + orientation.
8. Export iOS Godot vers Xcode, signing, test appareil.
9. Polish : obstacles, power-ups, sols thémés, audio, FX sobres.
10. Backlog : murs multi-cartes et paddle ennemi, après parité MVP.

**5 Risques Majeurs**
1. **Projection 3D pas alignée avec la 2D** : sensation de collision injuste.
2. **Divergence du core** si on modifie génération/physique pendant le portage.
3. **Effets trop lourds sur iOS Metal** : SSR/SDFGI/glow peuvent casser les perfs.
4. **Signing/export iOS** : templates Godot, Xcode, Team ID et profils peuvent bloquer tard.
5. **Multitouch/orientation** : mauvais mapping doigt/raquette ou rotation mal gérée peut rendre le jeu injouable.