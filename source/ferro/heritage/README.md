# Sources et ressources reprises de Ricochey

Ricochey Trip est parti de Ricochey. Il se compile depuis le seul
répertoire `source/ferro`. Il ne faut ni Unreal Engine, ni éditeur, ni paquet de projet externe.

- `moteur/` : logique C++ que le jeu réutilise pour la simulation,
  l’audio et la manette.
- `regles/` : trois fragments compilés avec le jeu (lecture des niveaux,
  géométrie des portes et progression).
- `niveaux/` : les trois packs intacts de 50 sections au format JSON.
- `ressources/` : textures et GLB nécessaires aux compilations natives.
  Le nouveau panorama HDR et les fonds d'écran sont générés par FERRO ;
  les titres historiques ne sont plus inclus.

Le projet d’origine, son éditeur et ses fichiers d’import ne sont pas
dans ce dépôt : le jeu et ses essais n’en ont pas besoin.
