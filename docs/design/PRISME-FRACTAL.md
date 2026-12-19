# Prisme fractal

La capsule Fog conserve sa physique et sa durée. Les veines n'apparaissent
que pendant la dose visuelle réelle et seulement devant des murs latéraux
rendus ; pas devant les sas, vitres ou galeries ouvertes. Une veine comporte
un tronc et trois générations de facettes ramifiées. Ses sommets reprennent
la même déformation 3D que la paroi sur laquelle ils s'ancrent ; sa croissance
reste dans le cinquième extérieur de la demi-largeur. Ce sont des volumes
décoratifs, jamais des obstacles ni des objets ramassables.

Un seul maillage réutilisé : 600 triangles par veine et au plus huit groupes
(4 800 triangles). Uniquement dans la vue principale, sans passe ni
échantillonnage de texture ajouté. Les couleurs dépendent de la profondeur et
des vraies normales des facettes. Les silhouettes, l'ouverture, les bords
du sas et la bille ne sont pas filtrés. En Confort pas de nouvelle géométrie
ni de nouvel éclairage.

## Recette native

Compiler en QA. Contrôle du Voyage : lancer `--essai` avec
`RICOCHEY_QA_POSE=fractal-vol RICOCHEY_QA_CONTE_VOYAGE=13 RICOCHEY_QA_MESURE=oui
RICOCHEY_QA_IMAGES=240 RICOCHEY_QA_FX=normal`. Avec `RICOCHEY_CAPTURES` et
`RICOCHEY_CLIP=oui`, le jeu rejoue la collecte en vol de `l12_p00`, véritable
Fog du secteur 13, sans injection de capsule. Référence Mac : collecte à
3 027,93, vol jusqu'à 4 925,52, 479 pas ; 4–6 veines pendant ce passage.
Les captures bloquantes ne doivent pas servir de banc de cadence.

Contrôle avant/pendant/après avec le banc fixe `vitrail-paysage` et
`vitrail-rasant`, capsule `fog`, âgée de 0, 1,6 ou 12 secondes ;
`RICOCHEY_QA_ECRAN=non`, `RICOCHEY_QA_ILLUSION_SOL=non`,
`RICOCHEY_QA_VITRAIL_REACTION=non`. Nommer les sorties
`<angle>-<avant|pic|fin|confort-sec|confort-actif>` et utiliser
`ComparerPrismeFractal.py`. Sur les deux angles 62,0 % et 50,5 % des pixels
changent fortement ; avant = après et Confort inchangé, centre de la bille
inchangé. Le test CPU `PrismeFractal.cpp` borne triangles, profondeur du
maillage et dégagement central.
