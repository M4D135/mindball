# Sources et ressources natives réutilisées

Ricochey se compile désormais depuis le seul répertoire `source/ferro`.
Il ne faut ni Unreal Engine, ni éditeur, ni paquet de projet externe.

- `moteur/` : logique C++ et harnais historiques que FERRO réutilise
  pour la simulation, l’audio, la manette et ses tests.
- `regles/` : trois fragments compatibles déjà compilés par FERRO
  (lecture des niveaux, géométrie des portes et progression), conservés
  à l’octet près tels qu’ils étaient générés avant la migration.
- `niveaux/` : les trois packs intacts de 50 sections au format JSON.
- `ressources/` : textures et GLB nécessaires aux compilations natives.
  Le nouveau panorama HDR et les fonds d'écran sont générés par FERRO ;
  les titres historiques ne sont plus inclus.

Le projet Unreal autonome, l’éditeur, leurs configurations, scripts,
fichiers d’import et assets spécifiques ne sont pas maintenus dans la
branche native. Ils sont récupérables par l’historique Git, sans réécrire
les anciennes versions : `git show ferro-mac-v0.1.2:source/unreal/README.md`, ou
`git worktree add --detach /chemin/vers/ricochey-historique ferro-mac-v0.1.2`.
Ce témoin n’est pas une dépendance du jeu ou des tests actuels.
