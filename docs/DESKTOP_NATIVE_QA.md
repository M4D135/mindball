# QA desktop native

Cette recette valide les paquets commerciaux eux-mêmes, pas la scène Godot ouverte dans l’éditeur. Elle complète la QA Web responsive et ne remplace jamais un essai sur le système d’exploitation vendu.

## État factuel des Sprints 21–25 — 11 juillet 2026

- **Linux natif : PASS.** Le paquet x86_64 a démarré sur david-pc sous Ubuntu 64 bits, avec Godot 4.7, Vulkan 1.4.329 et une NVIDIA GeForce RTX 5090. Le titre, D, Épisode 1, Espace, Q, S, P et C ont été exercés sur le vrai binaire Release.
- **Persistance Linux : PASS.** D a enregistré le format portrait, le lancement et le boost sont présents dans les métriques locales, le checkpoint reste actif, puis C reprend le même `run_id` après redémarrage.
- **Résolutions Linux Build 144 : PASS visuel.** Les rendus 800×600, 720×1280, 1280×720 et 2560×1080 ont les dimensions exactes, restent lisibles et ne produisent aucune ligne `ERROR:`. Le libellé interne qui passait derrière les boutons a été remplacé par `BUILD 144`, masqué quand il manque de place et séparé des commandes ailleurs.
- **Web Build 147 : PASS responsive.** Le canvas, son buffer et le viewport ont les dimensions exactes en 1280×720, 390×844 et 844×390. Le panneau Jeu complet reste entièrement borné, ses trois actions sont distinctes et la console ne contient ni erreur ni avertissement.
- **macOS natif, rendu et souris : PASS.** Le vrai bundle universel Release a démarré dans un HOME isolé avec Godot 4.7, Metal 4.0 et une Apple M5. Le bouton D a enregistré le format portrait, Épisode 1 s’est lancé, le clic droit a enregistré un boost, `QUIT` a exposé la reprise et le même `run_id` actif a été restauré après fermeture complète puis second lancement du bundle.
- **Résolutions macOS Build 145 : PASS visuel.** Le script natif a été rejoué après raccordement des cosmétiques et a produit 800×600, 720×1280, 1280×720 et 2560×1080, sans bord coupé ni erreur moteur/script. Les quatre PNG sont sortis à l’échelle logique 1× ; `allow_hidpi` est actif, mais ces captures Godot ne suffisent pas à certifier seules le backing Retina physique.
- **Lancement macOS fenêtré : CORRIGÉ.** Le runtime lisait auparavant seulement les arguments utilisateur et annulait le `--windowed` moteur en forçant le plein écran. Les deux canaux sont désormais reconnus ; le bundle corrigé a été observé dans une fenêtre standard 1280×720.
- **Clavier macOS : NON VALIDÉ.** L’outil d’automatisation atteint les clics du canvas mais pas les frappes Godot. Q, S, D, P et C doivent encore être rejoués sur clavier local AZERTY, ainsi que le plein écran et le backing Retina ; aucun PASS clavier n’est déduit des clics équivalents.
- **Probe Wine 9.0 : ÉCHEC DE COMPATIBILITÉ.** Le `.exe` s’arrête avant le log Godot avec `EXCEPTION_ACCESS_VIOLATION`, y compris en rendu OpenGL. Wine est une couche de compatibilité Linux : ce résultat **ne valide ni n’invalide Windows natif**.
- **Windows natif : NON VALIDÉ.** Le paquet doit encore être exécuté sur Windows 10/11 réel avec les sept cas `WIN-*` et des preuves locales.

Les preuves finales Linux sont conservées dans l’espace QA isolé du poste de test :

- run Q/S/D/P/C et reprise : `/home/david/tmp/ricochey-qa/sprint-21/build-144/native-smoke-release/` ;
- matrice : `matrix-800x600-hold/`, `matrix-720x1280-hold/` et `matrix-2560x1080-hold/` sous le même dossier `build-144/` ;
- SHA-256 Linux : `03eb6e15b93edc59f9545ccce76e37ce824ca31762ce7cde2e35a10d450ec024` ;
- SHA-256 Windows : `061c5eda1b6bb5b56ecc33204d8fb30d7930cb4ff093d8ea5378f7ef165d7f08`.

Les preuves macOS du Sprint 22 sont locales au Mac de recette :

- matrice Metal finale : `/tmp/ricochey-macos-qa/sprint-22/build-144/capture-matrix-v2/` avec `result.tsv`, quatre PNG et les logs associés ;
- scénario souris et reprise inter-processus : `/tmp/ricochey-macos-qa/sprint-22/build-144/interactive-v3/` ;
- checkpoint repris : `1783777880-76422572-2573551211`, actif au stage 1 avec 4 vies ;
- SHA-256 macOS universel : `def51877faaf8d9f99e0f3249bf8140b73d65ebaa9738bb6e31ef8f9cdd09c05`.

Régression Build 145 après le Sprint 23 :

- matrice Metal : `/tmp/ricochey-macos-qa/sprint-23/build-145/capture-matrix-v1/` ;
- SHA-256 macOS universel : `37e076f30fd8b9c9673c16e3bd45dff2a7cd92a6f2700f080c17d61a07396f6f` ;
- SHA-256 PCK Web : `7c45d04a6f08fbd7d38e1effaf0a98a7af47e18a2bd7eeaaa2d4e3c5e0078fe4`.

Régression Web Build 146 après le Sprint 24 :

- économie anti-farm et prochain objectif contrôlés en 1280×720, 390×844 et 844×390 ;
- SHA-256 PCK Web : `56f9751bedf56654b854d42abd732dc8d05666a3d4cac6f366a93415b57f175c` ;
- aucun paquet natif Build 146 n’est revendiqué : la dernière matrice macOS reste celle de la Build 145 ci-dessus.

Régression Web Build 147 après le Sprint 25 :

- offre Jeu complet contrôlée visuellement en 1280×720, 390×844 et 844×390, avec fermeture fonctionnelle et sans scroll ;
- SHA-256 PCK Web : `8d25c5eadf93736448a6836598543eda77550cca9d4aac2f6d3d7cd3acc7d9f1` ;
- aucun paquet natif Build 147 n’est revendiqué : la dernière matrice macOS reste celle de la Build 145 ci-dessus.

Ces chemins documentent le run courant ; ils ne sont ni embarqués dans le jeu ni utilisés par le script générique.

## Smoke test Linux reproductible

Prérequis : Linux x86_64, `xvfb-run`, `xdotool`, `ffmpeg`, `ffprobe`, `jq` et un paquet Ricochey extrait.

```bash
cd source/godot
./qa/linux_native_smoke.sh \
  --app /chemin/paquet/Ricochey \
  --output /chemin/neuf/ricochey-linux-qa
```

Le script refuse un dossier de sortie non vide. Il crée des HOME/XDG isolés, lance un serveur X virtuel de 1280×720, attend la vraie fenêtre Ricochey, lui donne explicitement le focus puis joue la séquence suivante :

1. capture du titre ;
2. `D`, puis `1` et `Espace`, avec capture du jeu lancé dans le format basculé ;
3. `Q`, `S`, puis contrôle des métriques ;
4. `P` et capture de la pause ;
5. fermeture, redémarrage, `C`, puis contrôle du même `run_id`.

Les touches sont maintenues 180 ms pour traverser au moins une frame ; D, `1`, Espace, S et C attendent ensuite un acquittement persistant avant de continuer. Chaque PNG est vérifié à la taille attendue. Les sorties `--log-file` de Godot et `stdout` sont conservées. Une ligne `ERROR:`, un focus adressé à une autre fenêtre, un réglage absent, zéro lancement, zéro boost, un checkpoint non actif ou une reprise différente fait échouer la commande. Le résultat machine est écrit dans `result.json`.

Une session Xvfb valide le binaire, le moteur de rendu et le chemin clavier dans un affichage isolé. Elle ne remplace pas un essai humain sur écran réel, avec gestionnaire de fenêtres, clavier local, mise à l’échelle et GPU d’entrée de gamme.

## Captures macOS reproductibles

Prérequis : macOS, les outils système `lipo` et `sips`, et le bundle universel Ricochey déjà exporté.

```bash
cd source/godot
./qa/macos_native_capture.sh \
  --app build-macos/Ricochey.app \
  --output /chemin/neuf/ricochey-macos-qa
```

Le script refuse un dossier de sortie non vide, confirme les architectures arm64 et x86_64, puis crée un HOME et un dossier temporaire distincts pour chaque format. Il lance le binaire Release en fenêtre sur Metal, attend `SHOT_OK`, refuse toute erreur moteur ou script, contrôle les dimensions PNG et accepte uniquement une échelle entière 1× ou 2×. Le bilan machine est écrit dans `result.tsv`.

Cette recette prouve le démarrage, le renderer et la géométrie du titre en 800×600, 720×1280, 1280×720 et 2560×1080. Elle ne presse aucune touche et ne certifie donc ni Q/S/D/P/C, ni le plein écran, ni la netteté du backing Retina sur l’écran physique.

## Matrice de recette

La source est `source/godot/qa/desktop_native_matrix.tsv`. Chaque OS possède les mêmes sept cas : boot, Q/S/D, pause, reprise, 800×600, 720×1280 et 2560×1080.

La matrice versionnée reste volontairement `TODO/PENDING` : une machine différente ne doit pas hériter d’un faux PASS. Pour une session de recette, copier le TSV dans le dossier de preuves, renseigner `PASS`, `FAIL` ou `BLOCKED`, puis indiquer un chemin de capture ou de log existant. Un verdict commercial demande que tous les P0 de l’OS ciblé soient `PASS`.

## Frontière des paquets publics

Le dossier `qa/` est exclu des huit presets, y compris Web Admin, macOS Admin et iOS Admin. `verify-admin-artifact.sh` inspecte aussi les binaires/PCK et bloque la construction si la matrice, le smoke Linux ou le script de capture macOS réapparaît dans un artefact. Les captures, profils isolés et logs restent hors Git.

## Prochaine boucle

1. Rejouer Q/S/D/P/C sur clavier AZERTY macOS, puis contrôler plein écran, backing Retina et un playtest de 15 minutes.
2. Rejouer `WIN-*` sur Windows 10 puis Windows 11 natifs, avec GPU Intel ou AMD si possible.
3. Compléter par un playtest humain de 15 minutes sur chaque OS, puis profiler le GPU le plus faible disponible.
