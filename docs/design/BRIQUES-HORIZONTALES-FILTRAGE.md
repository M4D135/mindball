# Balayage de quatre briques inclinées, sinus horizontal

Candidat isolé après e42d7d6. Briques `l19_o03`, `l36_o06`, `l38_o04`,
`l39_o03`. Restent 22 volumes inclinés hors qualification : 7 briques
move_y, 4 briques move_ab et 11 bumpers (voir TSV BRIQUESX).

Le seul motif de refus est un point confirmé intérieur par trois rayons
sur le maillage fermé non convexe Brick à sa vraie position au même temps.
Les plans-support calculés sur les sommets (dont axes et diagonales), dilatés
par la borne de déplacement pendant l'intervalle, ne font qu'élaguer.
Le sinus horizontal et le clamp sont ceux d'EffectiveObstacleCenter.
Par requête : 64 intervalles, huit subdivisions de profondeur et 24
parités maximum. À défaut de preuve positive, on n'interdit pas le renvoi.
Pour un placement immobile on vérifie seulement le temps final.

Témoin contrôlé, volontairement rapide : la brique est absente aux cinq
anciens échantillons, mais le volume exact contient le point XYZ
(0,0,803,6250) cm à t=0,001041667 s (fraction 0,125, centre=(0,0)).
Le vrai pas de Partie produit 0 Catch, 1 Miss, 0 faux impact. Frôlement
extérieur et mouvement déphasé à mêmes entrées produisent un vrai Catch,
zéro perte et exactement la trajectoire du témoin sans obstacle. Un second
essai traversant le coin biseauté de la boîte ne suffit pas à refuser : libre
avec et sans déphasage (budget 24 atteint), matière voisine confirmée en
une parité. Il s'agit de témoins temporels, pas d'un premier instant de
contact ni d'un déclenchement d'onde.

Résultats témoins CPU Mac et Spark identiques, anciens axes X/Y/A-B inclus.
Micro-banc diagnostic Mac (2 000 groupes, pas une mesure de jeu) :
133 µs par groupe des deux biseaux et de leur contretémoin, oracles compris ;
498 µs pour le groupe des trois vrais cas Partie et deux témoins.
Pas de rendu, installation, Voyage complet ni activation du pilote.
