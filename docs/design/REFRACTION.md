# Perception de bordure

Une capsule peut déformer le monde en profondeur et, en complément, la
perception autour du cockpit. Glue produit deux torsions en opposition et
une traînée violette/cyan ; Fog dessine deux filaments bleus et verts avec
un étirement plus long. Cette couche ne déplace ni le monde physique ni la
caméra et ne remplace aucun modèle 3D. Aucune alternance plein écran ni
luminosité ajoutée uniformément. Confort garde le rendu actuel.

La lecture des quatre angles du décor réutilise la même passe HDR.
Le centre reste fixe ; on exclut jusqu'à six billes, les contours des deux
raquettes ainsi que les vraies ouvertures de porte projetées, lèvre
comprise. Le déport et le rééchantillonnage sont limités par la distance
jusqu'au masque le plus proche : ni fantôme d'une bille latérale, ni
déformation du passage. Les ouvertures surnuméraires sont réunies dans un
masque conservateur. L'interface est toujours composée en dernier.

## Contrôles natifs

- En vol partir de `RICOCHEY_QA_POSE=conte-vol` au secteur Voyage 12 avec
  `RICOCHEY_QA_CONTE_VOYAGE=12` et de `fractal-vol` au secteur 13. Le banc
  place la raquette près du vrai Glue/Fog, puis suit la simulation
  sans charger la sauvegarde du joueur ni créer d'objet.
- Fixer les poses `vitrail-paysage` et `vitrail-rasant`, avec
  `RICOCHEY_QA_VITRAIL_CAPSULE=glue|fog`, `RICOCHEY_QA_MIRAGE_MULTI=oui`,
  `RICOCHEY_QA_ILLUSION_SOL=non`, `RICOCHEY_QA_VITRAIL_REACTION=non`.
  Capturer `<angle>-<capsule>-<phase>/Pose-Unreal.png` aux âges (env
  `RICOCHEY_QA_MIRAGE_AGE`) avant 0, pic 1,6, fin 12 et témoin 1,6 avec
  `RICOCHEY_QA_REFRACTION=non`. Pour Glue seulement : aux deux angles,
  témoin et actif en Confort à 1,6 s. Lancer `ComparerRefraction.py`.
- `OptiquePassage.cpp` vérifie les ouvertures inclinées, décalées, près de
  la caméra, avec épaisseur, et la réunion conservatrice des masques.

Aux deux angles, le pic change fortement 13,7–19,7 % du pourtour par rapport
au témoin à même géométrie. Après retrait du témoin de chaque capsule,
23,5–25,5 % du pourtour distingue leurs signatures. Trois centres de
billes, cible centrale et contour central du sas exacts. Retour et
Confort bit à bit. Banc local Mac ; il ne valide pas toute la jouabilité,
les petits GPU ni Windows.
