# QA desktop native

Cette recette valide les paquets commerciaux eux-mêmes, pas la scène Godot ouverte dans l’éditeur. Elle complète la QA Web responsive et ne remplace jamais un essai sur le système d’exploitation vendu.

## État factuel du Sprint 21 — 11 juillet 2026

- **Linux natif : PASS.** Le paquet x86_64 a démarré sur david-pc sous Ubuntu 64 bits, avec Godot 4.7, Vulkan 1.4.329 et une NVIDIA GeForce RTX 5090. Le titre, D, Épisode 1, Espace, Q, S, P et C ont été exercés sur le vrai binaire Release.
- **Persistance Linux : PASS.** D a enregistré le format portrait, le lancement et le boost sont présents dans les métriques locales, le checkpoint reste actif, puis C reprend le même `run_id` après redémarrage.
- **Résolutions Linux Build 144 : PASS visuel.** Les rendus 800×600, 720×1280, 1280×720 et 2560×1080 ont les dimensions exactes, restent lisibles et ne produisent aucune ligne `ERROR:`. Le libellé interne qui passait derrière les boutons a été remplacé par `BUILD 144`, masqué quand il manque de place et séparé des commandes ailleurs.
- **Web Build 144 : PASS responsive.** Le canvas a été contrôlé en 1280×720, 390×844 et 844×390 ; D bascule bien le monde, le titre reste complet une fois le remplissage initial terminé et la console navigateur ne contient ni erreur ni avertissement.
- **Probe Wine 9.0 : ÉCHEC DE COMPATIBILITÉ.** Le `.exe` s’arrête avant le log Godot avec `EXCEPTION_ACCESS_VIOLATION`, y compris en rendu OpenGL. Wine est une couche de compatibilité Linux : ce résultat **ne valide ni n’invalide Windows natif**.
- **Windows natif : NON VALIDÉ.** Le paquet doit encore être exécuté sur Windows 10/11 réel avec les sept cas `WIN-*` et des preuves locales.
- **macOS natif interactif : À REJOUER.** L’export universel arm64/x86_64 est contrôlé structurellement, mais les sept cas `MAC-*` restent `TODO` dans cette matrice.

Les preuves finales Linux sont conservées dans l’espace QA isolé du poste de test :

- run Q/S/D/P/C et reprise : `/home/david/tmp/ricochey-qa/sprint-21/build-144/native-smoke-release/` ;
- matrice : `matrix-800x600-hold/`, `matrix-720x1280-hold/` et `matrix-2560x1080-hold/` sous le même dossier `build-144/` ;
- SHA-256 Linux : `03eb6e15b93edc59f9545ccce76e37ce824ca31762ce7cde2e35a10d450ec024` ;
- SHA-256 Windows : `061c5eda1b6bb5b56ecc33204d8fb30d7930cb4ff093d8ea5378f7ef165d7f08`.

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

## Matrice de recette

La source est `source/godot/qa/desktop_native_matrix.tsv`. Chaque OS possède les mêmes sept cas : boot, Q/S/D, pause, reprise, 800×600, 720×1280 et 2560×1080.

La matrice versionnée reste volontairement `TODO/PENDING` : une machine différente ne doit pas hériter d’un faux PASS. Pour une session de recette, copier le TSV dans le dossier de preuves, renseigner `PASS`, `FAIL` ou `BLOCKED`, puis indiquer un chemin de capture ou de log existant. Un verdict commercial demande que tous les P0 de l’OS ciblé soient `PASS`.

## Frontière des paquets publics

Le dossier `qa/` est exclu des six presets, y compris Web Admin. `verify-admin-artifact.sh` inspecte aussi les binaires/PCK et bloque la construction si la matrice ou le script Linux réapparaît dans un artefact public. Les captures, profils XDG et logs restent hors Git.

## Prochaine boucle

1. Rejouer `WIN-*` sur Windows 10 puis Windows 11 natifs, avec GPU Intel ou AMD si possible.
2. Rejouer `MAC-*` sur Apple Silicon et vérifier clavier AZERTY, plein écran, Retina et reprise.
3. Compléter par un playtest humain de 15 minutes sur chaque OS, puis profiler le GPU le plus faible disponible.
