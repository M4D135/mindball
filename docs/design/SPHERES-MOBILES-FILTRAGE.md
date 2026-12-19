# Balayage dans le mouvement — sphères inclinées move_x

En complément des 18 sphères fixes, ce lot candidat n'ajoute que
les quatre inclinaisons utilisant le déplacement sinus horizontal
(`l15_o03`, `l32_o06`, `l34_o04`, `l35_o03`). Les sphères `move_y`
et `move_ab`, briques et bumpers ne sont pas incluses. Aucun
changement de locomotion, de loi du renvoi ni d'enregistrement de
partie ; aucun branchement au rendu, à l'onde ou au son.

Le vrai centre est lu par la même fonction que le moteur et la scène,
au temps du segment. La vitesse maximale du sinus et son clamp bornent
le déplacement du centre à l'intérieur d'un intervalle ; une corde
dans le maillage à facettes dilaté permet d'écarter le cas certainement
libre. Un volume pris à une pose fixe (ou une distance au centre) ne
peut pas suffire à refuser. Pour refuser on exige un point effectivement
intérieur, au centre déplacé de cet instant. La limite est 192
intervalles/profondeur 12, avec marge flottante ; une frontière indécise
laisse le comportement précédent, sans promesse de couverture de toute
tangence arbitrairement fine. Un service immobile est testé au temps
final du pas, puisqu'il ne se trouvait pas là aux instants antérieurs.

Le banc `SphereMobile` utilise une vraie Partie avec une sphère
**contrôlée de recette**, plus rapide que les quatre obstacles livrés.
Les cinq anciens échantillons sont libres, mais un passage intérieur
est trouvé entre 0 et 1/4 de tick : témoin vers 0,000764211 s,
fraction 0,091705, point (0 ; 0 ; 803,7249) cm, centre mobile
(−5,74094 ; 0). C'est le premier intérieur confirmé du sous-intervalle,
pas une annonce de premier contact physique à la précision du son.
Le trajet producteur du faux renvoi émet un seul vrai PaddleMiss,
ni PaddleCatch ni événement d'impact synthétique. Le même trajet
simplement déphasé (et le trajet au bord à y=6,05 cm) conserve le
PaddleCatch légitime et exactement l'état du témoin sans obstacle,
sans impact ni sanction. Aucun test de rendu ou Voyage complet n'est
déduit de ce seul banc.
