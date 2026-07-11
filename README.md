# games-lab — archive RICOCHEY (dépôt gelé)

⚠️ **Ce dépôt est un instantané historique, figé au 2026-07-06. Le développement de RICOCHEY continue dans [M4D135/ricochey-pack](https://github.com/M4D135/ricochey-pack) — c'est là qu'il faut aller pour le jeu à jour.**

## Ce que contient ce dépôt

Il s'agit du « pack » RICOCHEY tel qu'il existait début juillet 2026, au moment de la migration du projet vers son dépôt dédié :

- `source/godot/` — le jeu RICOCHEY (Godot 4.7) : cœur de simulation déterministe (`core/`), rendu 3D natif (`main3d.gd`), campagne de niveaux, bot de démo, tests (`run-tests.sh`, golden bit-exact).
- `levels/` — les niveaux de la campagne au format JSON.
- `server/` + `fetch-levels.sh` / `push-levels.sh` — petit serveur et scripts de synchronisation des niveaux.
- `docs/` — design doc, guide de build iOS, journal du projet et notes de conception de l'époque.
- `maquette_captures/`, `reference_captures_original/` — captures de référence visuelles.

## Pourquoi il est gelé

Le contenu a été repris tel quel dans `ricochey-pack`, qui a continué à évoluer depuis (équilibrage de la campagne 50 niveaux, éditeur live 3D, effets de rendu, exports iOS, etc.). Ce dépôt-ci n'a plus reçu de commit depuis le 2026-07-06 et n'en recevra plus.

**Pour jouer, builder ou contribuer : utilisez `ricochey-pack`.** Ce dépôt n'est conservé que comme archive.
