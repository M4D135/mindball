# Transe en volume

Un ramassage anime réellement les sommets du sol, des murs et du plafond
pendant la fenêtre 5,5–9,5 s de sa capsule. Les quatre familles déplacent la
peau différemment (lobes, plaques obliques, lentilles ou torsades). Elles
modifient la palette des matériaux à même la scène et sa lumière apparente :
ni écran 2D ni symbole plaqué. Déformation dans un repère monde, mêmes
coordonnées aux arêtes de la peau, normales recalculées. Le champ se replie
progressivement sur les sas proches, sur la coque et dans le lointain.

Seule la peau située autour de l'enveloppe physique s'écarte. Les rails
d'origine conservent leur rôle de repères et le sas, la raquette, les billes,
la caméra et toutes les collisions restent à leur place. Effet de rebond
indépendant ; pas de déformation de la scène en Confort.

## Vérification native Mac

Ce banc met une capsule sur la trajectoire puis passe par le vrai ramassage.
La pose est figée pour distinguer l'animation de la peau de celle du joueur.
Pour les angles `paysage`, `rasant` et les capsules `bigger`, `slow`,
capturer `<angle>-<capsule>-<phase>/Pose-Unreal.png` dans l’app QA (`--essai`) :
- `RICOCHEY_QA_POSE=vitrail-<angle>`, `RICOCHEY_QA_VITRAIL_CAPSULE=<capsule>`.
- `RICOCHEY_QA_MIRAGE_AGE` à 0 (avant), 1.6 (pic), 12 (fin).
- À 1.6, capturer aussi `volume` avec `RICOCHEY_QA_VOLUME_TEINTE=non`.
- Capturer Bigger aux deux angles en Confort, phases `confort-avant` et
  `confort-pic` (`RICOCHEY_QA_FX=confort`, sinon `normal`).
- Mettre `RICOCHEY_QA_ECRAN=non`, `RICOCHEY_QA_ILLUSION_SOL=non`,
  `RICOCHEY_QA_VITRAIL_REACTION=non` et choisir le dossier
  `RICOCHEY_CAPTURES`. Lancer ensuite
  `python3 source/ferro/tests/ComparerTranseVolume.py <dossier>`.

Les 20 captures Mac valident le retour exact à l'image initiale et Confort
inchangé. Déplacement seul : 37,0–49,4 % des pixels changent d'au moins
28/255 sur un canal ; volume et nouvelle palette : 49,1–63,8 %. Le test porte
sur deux silhouettes optiques, pas sur la fluidité d'une partie complète.
