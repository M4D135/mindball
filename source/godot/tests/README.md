# Tests du cœur Ricochey

Lancer tous les tests : `./run-tests.sh` (depuis `source/godot/`). Nécessite Godot 4.7 (`$GODOT` ou dans le PATH).

## Vue d'ensemble

46 tests headless (`tests/test_*.gd`), lancés un par un via `--headless --script`. Chacun doit afficher `✅` et `quit(0)`.

| Test | Rôle |
|---|---|
| `test_level.gd` | **Golden TS gelé** : empreinte de `gen_chunk` vs `level_ref.json` (produit par le vrai `level.ts`). Conformité Godot↔TypeScript, bit-exact (58 chunks, 18 244 valeurs). |
| `test_level_ext.gd` | **Golden étendu** : champs gameplay ignorés par le TS (`brickWall`, `brickTotal`, `wallGroup`, `cleared`, `label`, `multi`+grille). Auto-calibré sur le Godot courant via `level_ref_ext.json` (5 451 valeurs). Garde-fou de régression Godot-à-Godot. |
| `test_robustness.gd` | **Reproductibilité** (2 runs identiques → état identique, valide le tick-pur) + **collisions ciblées** (gate trou/plein, pierce, brick, iris) + **bornes** (hash_seed, stagecode). |
| `test_game.gd` | Garde-fous structurels : bot-progress (l'IA traverse ≥ 8 stages), no-coast (joueur passif perd vite), snapshot 2P complet (anti-fuite). |
| `test_rng.gd` / `test_stagecode.gd` | Bit-exact vs TS (mulberry32, FNV-1a UTF-16, codes de stage). |
| `test_multi.gd` / `test_enemy.gd` | Déterminisme + jouabilité des features backlog (murs multi-cartes : chemin BFS garanti ; paddle ennemi : vitesse bornée). |
| `test_audio.gd` / `test_storage.gd` / `test_progression.gd` / `test_constants.gd` | Unitaires (audio procédural, sauvegarde, progression shop, constantes). |
| `test_cosmetics.gd` | Cinq styles bille + cinq styles raquette, traitements chrome, timbre audio, cartes tactiles et achat/équipement atomique en éclats locaux. |
| `test_economy_pacing.gd` | Cinq runs de démo contractuels, premier style au run 3, route d’achat et plafonds anti-farm score/XP par stage. |
| `test_commerce.gd` | Démo cinq stages, sandbox explicite, cache/backup, prix localisé et cycle StoreKit asynchrone jusqu’au remboursement/révocation. |
| `test_demo_completion.gd` | Victoire et récompense visibles avant l’offre, achat en second geste, retour menu et paywall borné desktop/portrait/paysage. |
| `test_mobile_controls.gd` | Contrat mobile : NORMAL par défaut, migration de l’ancien réglage, mode 1 DOIGT sans avance automatique, boost impulsionnel, gestes 2/3 doigts et isolation du desktop. |
| `test_onboarding.gd` | Tutoriel jouable en trois étapes, agrégats locaux de première minute, persistance atomique et récupération après corruption. |
| `test_accessibility.gd` | Normalisation des réglages visuels, palette assistée bleu/orange et facteur HUD 100/124 %. |
| `test_run_checkpoint.gd` | Reprise de run atomique, bornage anti-corruption, état terminal idempotent et récupération depuis le backup. |
| `test_daily_challenge.gd` | Date UTC, seed stable, sélection en cinq paliers, best/série locale, idempotence et checkpoint quotidien daté. |
| `test_game_center.gd` | Initialisation optionnelle, file hors ligne atomique, coalescence du best, contexte jour/règles, retry et acquittement exact. |
| `test_performance_medals.gd` | Seuils temps/précision/ricochets, pénalité de mort, packing compact et fusion du meilleur rang par axe. |
| `test_campaign_map.gd` | Découpage 50 stages/13 chapitres, prochain palier, verrous, relecture et agrégation des médailles du bon mode. |
| `test_campaign_pacing.gd` | Récupération de vies après validation, plein de chapitre, isolation du mode Infini et tuning mesuré des niveaux 7/9. |
| `test_feedback_settings.gd` | Valeurs/migration son-vibrations, roundtrip de profil, mute immédiat et géométrie du panneau desktop/portrait/paysage compact. |
| `test_performance_profile.gd` | Choix FLUIDE/QUALITÉ pour Web tactile, iOS, Android et desktop, y compris appareils reconnus haut de gamme. |
| `test_performance_budget.gd` | Seuils p99, draw calls, primitives et mémoire vidéo appliqués au profil FLUIDE. |
| `test_export_presets.gd` | Contrat des cinq cibles publiques sans ressources admin, variantes Web/macOS/iOS Admin séparées, bundles isolés, iOS App Store/arm64/A12, StoreKit 2 et Game Center hashés/activés, macOS universel, PCK Windows séparé et icône 1024² sans alpha. |
| `test_release_readiness.gd` | Pages Support/Confidentialité, contact public, manifeste iOS, garde-fous du build, limites de métadonnées FR/EN, achats intégrés et blocages de soumission. |
| `test_local_telemetry.gd` | Opt-in désactivé par défaut, schéma minimisé, FIFO 256, chemins de test isolés, backup dès la première sauvegarde, export et effacement complet. |
| `test_episode_catalog.gd` | Trois packs fixes de 50 stages, Épisode 1 disponible, futurs épisodes non lançables, migration des anciens noms et Infini procédural. |
| `test_passage_safety.gd` | Audit individuel des 395 ouvertures : tolérance de visée, portée de raquette, triangles minimum et extrémités des sliders. |
| `test_admin_access.gd` | Code hashé, accès Options, God Mode, profil complet volatile/restauré, garde localhost/debug+feature et retrait/inclusion des artefacts. |
| `test_store_capture.gd` | Plan de dix captures iPhone/iPad aux pixels Apple exacts, mode Debug isolé, pipeline PREVIEW et séparation score/FPS/commandes tactiles. |
| `test_ios_device_qa.gd` | Préflight Xcode/signature/DDI sans mutation, consentements Apple explicites, matrice iPhone/iPad/sandbox/captures et preuves obligatoires. |
| `test_desktop_native_qa.gd` | Libellé de build sans chevauchement, smoke Linux isolé Q/S/D/reprise, lancement fenêtré et captures Metal macOS, matrice native et séparation des ressources QA. |

## Goldens & régénération

Deux goldens, deux rôles distincts :

- **`level_ref.json`** (TS, **gelé**) — produit par `genref.ts` depuis le vrai `web/src/core/level.ts`. La source TS étant absente de ce paquet, **ne pas régénérer** ce fichier depuis ici (il est la référence de conformité figée). Le test tolère 1e-4 (les transcendantales du TS vs GDScript divergent au-delà).
- **`level_ref_ext.json`** (Godot, **re-calable**) — produit par `regen_golden_ext.gd` depuis le code Godot courant. **À régénérer après tout changement délibéré de la génération** :
  ```bash
  ./run-tests.sh --regen      # regen level_ref_ext.json puis lance les tests
  # ou directement :
  godot --headless --path . --script res://tests/regen_golden_ext.gd
  ```
  Ainsi que `regen_golden.gd` pour `level_ref.json` (uniquement si tu assumes un re-calage du golden TS — rare).

## Outils QA (hors `test_*.gd`, ne sont PAS lancés par `run-tests.sh`)

Scripts `qa_*.gd` d'investigation (détection de triche/tunneling, sweep de difficulté, dump de params de gate bloquant) et `shot.gd` (capture PNG de rendu). `qa_first10_novice.gd` ajoute latence, quantification et erreur déterministe pour comparer le pacing des dix premiers stages ; `qa_cosmetic_economy.gd` joue cinq runs modélisés de la démo et publie `ECONOMY_JSON`, sans se présenter comme un playtest humain ; `qa_record_official_replay.gd` accepte `--pad-speeds=640:9000,720:12000` pour régénérer les pistes multi-largeurs. `qa_render_profile.gd` mesure la vraie scène rendue et publie un `PERF_JSON` avec verdict de budget. Lancés ponctuellement en `--script`.

## Convention

Un test « bit-exact » signifie ici : tolérance ≤ 1e-9 sur les valeurs discrètes/entières (goldens étendus, RNG, stagecode), 1e-4 sur le golden TS (transcendantales). La **reproductibilité déterministe** (même seed → même couloir → même état final) est validée par `test_robustness.gd`, pas par les goldens de génération.
