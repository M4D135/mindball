# Serre hydroponique du Voyage

Activer seulement sur la section voulue : `s.Status = "serre-voyage"`.
La scène repousse les parois opaques dans deux niches de 248 cm, mais
la boîte de jeu ne change pas. Les vitrages, structures et plantes
restent derrière les plans latéraux. Les fermetures, l'objectif, la
bille et la raquette sont inchangés. Aucun vol à travers une surface
solide n'est ajouté.

Les arbres et fougères sont deux maillages 3D originaux réutilisés ;
leur silhouette provient des feuilles triangulées, non d'un panneau
alpha. Le matériau ne dépend pas de textures et travaille avec une
lumière stable. Les tailles, teintes et travées alternent avec des
graines fixes. Les fougères et arbres hors du champ utile sont écartés
avec des distances séparées. Toute plante reste à l'extérieur du
gabarit même lorsque la fenêtre change de proportions.

`tests/Serre.cpp` vérifie les bornes, les variantes dimensionnelles
et le plafond des appels de dessin. Le rendu ne remplace ni les
collisions ni la qualification des performances sur Windows.

## Condensation

Les deux vitres ont deux tailles de gouttes irrégulières : des calottes en
microrelief optique, ancrées en coordonnées du panneau, avec normale courbe,
réflexion directionnelle et reflet humide au bord. L'anticrénelage dérivé des
pixels réduit les gouttes lointaines. La scène n'ajoute ni objet, ni passe,
ni particules dans le corridor. Le mode Confort conserve des gouttes statiques
plus mates (pas de pulsation). Les bonus transparents n'utilisent pas ce
matériau. L'effet ne simule ni fluide, ni réfraction de la scène Metal.

Contrôle natif QA : `RICOCHEY_QA_POSE=serre` (distance locale par défaut
1 680 cm, modifiable via `RICOCHEY_QA_SERRE_DISTANCE`). Faire une capture
normale et Confort, chacune avec et sans `RICOCHEY_QA_CONDENSATION=non`,
puis donner les quatre PNG à `tests/ComparerCondensation.py`. Sur le Mac
M5, à 1 100 × 690, 11 209 pixels latéraux diffèrent, dont 6 134 de 8/255
ou plus, contre 4 520 en Confort. Les 36 % centraux restent identiques.

Banc court sur la vraie fenêtre : `RICOCHEY_QA_CHOIX_VOL=serre`,
`RICOCHEY_QA_MESURE=oui`, `RICOCHEY_QA_IMAGES=250`. Sans/avec/avec/sans,
p95 GPU : 9,630 / 9,746 / 9,696 / 9,375 ms (M5, 2 200 × 1 380, MSAA 4×).
Les quatre séquences ont les mêmes 476 pas et le même impact, avec 220
présentations chacune et aucun intervalle supérieur à 25 ms. Ce sont des
essais courts sur une seule machine.

## Ramure végétale

Référence de direction visuelle consultée en lecture seule : Bitume
`2e865fd6`, `src/botanique.js` (tubes cintrés aux anneaux lissés, branches
ramifiées, groupes organiques hors des parties en bois) et
`src/decor.js` (variation stable des pigments par arbre).
La recette de Ricochey est propre à l'échelle de ses niches : un fût
à neuf pans et quatre contreforts, neuf branches courbes portant trois
groupes distincts, et trois petites pousses à la cime. Les feuilles
triangulées ont une nervure bombée, des ombres de groupe, une cire
spéculaire douce et restent opaques. L'écorce a des normales courbes et
un grain filtré par taille à l'écran. Les perches éloignées, l'échelle,
l'orientation opposée d'une partie des arbres et le pigment changent
d'une travée à l'autre sans hasard par image.

Un tampon par forme : 2 354 triangles pour l'arbre, 972 pour la fougère
inchangée, pas de nouveau dessin ni de changement du gabarit jouable.
`tests/Serre.cpp` borne les triangles et vérifie que le décor ne franchit
jamais les plans latéraux. Sur quatre captures Metal prises à la même
pose (`RICOCHEY_QA_POSE=serre`), la retouche change la végétation et
son reflet, sans modifier l'axe de jeu en normal et à un pixel de 1/255
près en Confort. `tests/ComparerArbresSerre.py` reproduit le test.

À 2 200 × 1 380 et MSAA 4×, le couple consécutif complet (nouveau puis
ancien) donne p95 GPU 13,411 et 13,893 ms, p95 image 16,667 ms dans les deux
cas (220 présentations, 476 pas, un impact), avec un et trois intervalles
au-delà de 25 ms. Deux précédents témoins incomplets sont écartés. Ces
mesures brèves ne prouvent aucun gain de coût ni une cadence Windows.
