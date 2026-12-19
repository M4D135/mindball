# Vue de la verrière au titre

`Pont-R01.jpg` est une pose du chemin réel de Ricochey FERRO dans le
Vortex, produite par Metal avec le build 37. Le Vortex garde son ouverture
circulaire, les reflets du damier et les parois métalliques : plus de
panneaux de symboles plaqués. La sphère et la raquette sont des éléments
réels du jeu. Sans texte ni HUD, sans capsule, sans montage, sans IA et
sans illustration d'un autre moteur.

Reproduction : binaire QA, `RICOCHEY_QA_POSE=vitrail-paysage`,
`RICOCHEY_QA_TABLEAU=non`, `RICOCHEY_QA_SPECTACLE=non` et dossier
`RICOCHEY_CAPTURES`. Encoder la capture native en JPEG. macOS et Windows
chargent le même asset depuis leur bundle ; le tracé fixe intégré reste
disponible comme repli sans fichier.

Sous Windows, le JPEG est copié sans réencodage dans `Ressources`. GDI+
conserve la même fenêtre proportionnelle et l’ancre verticale 0,54 ; les
polices et l’interpolation restent natives de chaque système.
