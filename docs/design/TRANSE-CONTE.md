# Vision du Conte

La capsule Glue conserve ses règles et déclenche en mode normal un tunnel
gothique : le damier se plisse en relief, des plis traversent la peau latérale,
la palette vire porcelaine et améthyste. Des arcs doubles asymétriques et une
volute roulée prennent forme autour du vrai passage en trois dimensions.
Pas de plan illustré collé sur les murs, pas de filtre de couleur plein écran.

Les arcs sont limités aux portes à ouverture unique. Leur profil est adapté
au contour : boîte englobante pour les formes non elliptiques, ellipse mise
à l'angle réel pour les trous ronds et ovales. La coupe centrale appartient
toujours au véritable modèle de porte ; les volumes optiques restent à
l'extérieur, même vus de biais. Repli avant le cockpit, aucune modification
des collisions, de la caméra, de la raquette et des règles du pickup.
Confort ne construit aucune arche et n'applique ni plis ni changement de
palette. Aucun écran fortement éclairé ou clignotant n'est ajouté.

## Bancs Mac

- `source/ferro/tests/TranseConte.cpp` vérifie les deux profils (ouvertures
  rectangulaire et elliptique), la profondeur des tubes et la marge de
  dégagement des triangles dans le plan.
- En pose `vitrail-paysage` et `vitrail-rasant`, compiler en QA et prendre
  les photos de collecte `glue` aux âges 0, 1,6 et 12 s. Noms des dossiers
  `<angle>-avant`, `<angle>-pic`, `<angle>-fin`; répéter les deux premières
  avec `RICOCHEY_QA_FX=confort` dans `<angle>-confort-sec` et
  `<angle>-confort-actif`. Désactiver `RICOCHEY_QA_ECRAN`,
  `RICOCHEY_QA_ILLUSION_SOL` et `RICOCHEY_QA_VITRAIL_REACTION`, exécuter
  `ComparerTranseConte.py` sur les dix photos.
- En vol authentique, lancer une compilation QA avec
  `RICOCHEY_QA_POSE=conte-vol RICOCHEY_QA_STAGE=11 RICOCHEY_QA_FX=normal`
  et, pour les captures, `RICOCHEY_CLIP=oui RICOCHEY_CAPTURES=<dossier>`.
  Le banc positionne la raquette près du vrai Glue écrit dans le niveau,
  sans créer de bonus, puis exécute la boucle de simulation sans intervention.
  Ne pas utiliser les captures PNG pour mesurer la cadence.
- Pour contrôler le parcours public du Voyage plutôt que le pack Épisode
  isolé, ajouter `RICOCHEY_QA_CONTE_VOYAGE=12` à cette recette. La
  reprise est construite en mémoire et ne lit ni n'écrit de sauvegarde.
  Le test Mac du 19 décembre a collecté l'objet existant à z=6492,69 cm
  puis poursuivi jusqu'à z=8390,28 cm, avec un à deux sas déformés et
  479 pas réels. Cette courte fenêtre ne qualifie pas tout le Voyage.
