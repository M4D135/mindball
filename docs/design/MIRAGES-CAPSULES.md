# Visions des capsules

En mode Normal, seule la prise d'une capsule enclenche le traitement fort. Les
enveloppes progressives existantes durent de 5,5 à 9,5 s. Quatre familles :
kaléidoscope Prisme, pistes VHS angulaires, lentilles Orbites et Courant en
doubles hélices. Le filtre ne dessine aucun symbole plaqué à l’écran ; les
apparitions figuratives relèvent des objets 3D de la scène. Les déformations
sont optiques, sans collision ni modification du cadrage. La visée centrale,
les billes et les contours de la raquette sont réservés au rendu normal ; le
HUD reste composité au-dessus.
Le mode Confort ne prend pas le chemin optique fort. Aucun éclair global,
aucun pass GPU supplémentaire ni nouvelle lecture de texture.

## Vérification Mac

Le mode d'essai natif utilise une pose fixe et collecte deux capsules via le
ramassage normal (Bigger et Slow), tandis que la scène est tenue stable pour
isoler le rendu. Capturer `Pose-Unreal.png` dans les sous-dossiers
`{bigger,slow}-{avant,pic,fin,confort-sec,confort-actif}` en lançant
`Ricochey.app/Contents/MacOS/Ricochey --essai` sur une compilation QA, avec
`RICOCHEY_QA_POSE=vitrail-paysage`, `RICOCHEY_QA_VITRAIL_CAPSULE=bigger|slow`,
`RICOCHEY_QA_MIRAGE_AGE=0|1.6|12`, `RICOCHEY_QA_FX=normal|confort`,
`RICOCHEY_QA_ILLUSION_SOL=non`, `RICOCHEY_QA_VITRAIL_REACTION=non` et
`RICOCHEY_CAPTURES` vers le sous-dossier. Exécuter
`python3 source/ferro/tests/ComparerCapsulesFortes.py <racine-des-captures>`.

À 1100×690 sur le Mac pilote : 24,1 % (Prisme) et 22,5 % (Courant/Slow) des
pixels de la couronne extérieure changent d'au moins 40/255 sur un canal ;
16,9 % distinguent les deux signatures après retrait de leurs témoins
respectifs. Aucun pixel modifié dans la zone centrale du test. Avant/après et
Confort avec/sans effet sont égaux bit à bit pour les captures. Ce contrôle
isole le rendu des capsules ; il ne valide ni le son ni la cadence en course.
