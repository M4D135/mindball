# Transe forte

Deux signatures reprennent le monde en profondeur en plus de la perception
du pilote : Glue plisse le tunnel en accordéon oblique, Fog creuse des
cavités minérales à trois échelles et étire la réfraction radialement.
Le reste des capsules, la poussée et les accents de chapitre gardent le
même traitement. Les déformations reculent vers l'extérieur seulement,
se replient sur les vrais sas et n'entrent jamais dans la physique.
Aucune hausse du niveau audio, aucun flash uniforme ou stroboscope.

Les tours de réfraction restent dans la même passe HDR. Même avec
l'étirement maximal, le parcours de la lecture colorée reste à moins de
81,2 % de la bande libre. La marge euclidienne minimale pour l'ellipse des
billes vaut 87 % de la bande calculée : les masques de la bille centrale,
des billes latérales, des raquettes et des ouvertures ne peuvent pas être
traversés par une copie fantôme. HUD composé ensuite, comme auparavant.

## Recette native

Compiler en QA et lancer avec `--essai`. Poser `vitrail-paysage` puis
`vitrail-compact`, `RICOCHEY_QA_VITRAIL_CAPSULE=glue|fog`,
`RICOCHEY_QA_MIRAGE_MULTI=oui`, `RICOCHEY_QA_ILLUSION_SOL=non`,
`RICOCHEY_QA_VITRAIL_REACTION=non`. Pour chaque pose et capsule :
- `avant`, `pic`, `fin` aux âges `RICOCHEY_QA_MIRAGE_AGE` 0, 1,6 et 12.
- `temoin` au pic avec `RICOCHEY_QA_TRANSE_FORTE=non` (shaders v41).
- `volume` et `volume-temoin` au pic avec `RICOCHEY_QA_REFRACTION=non`
  isolent le vrai modelage de la peau, indépendamment de la perception.
- Pour Glue en Confort, sorties `confort-actif` et `confort-sec`
  au pic, traitement fort activé puis désactivé.
- Écrire les images dans `<angle>-<capsule>-<phase>/Pose-Unreal.png`
  et lancer `ComparerTranseForte.py`.

Le banc en vol `conte-vol` au secteur Voyage 12 et `fractal-vol` au secteur
13 contrôle deux collectes authored sans ajouter de bonus. Ces contrôles
Mac ne qualifient ni les petits GPU ni la déclinaison Windows.

Les 28 poses 1100×690 et 440×680 passent. Sur ces poses, entre la v41 et
la transe renforcée, 26,7 % (Glue) et 38,0 % (Fog) de la périphérie
changent fortement en paysage ; 14,8 % / 18,2 % en portrait où le sas
est plus proche et occupe davantage l'image. Sans filtre, les formes
seules changent 23,1 % / 30,3 % en paysage, 9,8 % / 9,9 % en portrait.
En pose fixe, le retour et Confort sont exacts bit à bit ; trois billes
et le contour du sas sont identiques au témoin à même géométrie.
