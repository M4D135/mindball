# Trois fronts concentriques autour du vrai contact

Le premier profil circulaire du pilote 31 mélangeait une seule crête et
sa traînée, ce qui apparaissait souvent comme deux taches déformées à
l'intersection des surfaces. Désormais, un seul contact de la simulation
porte un train de trois crêtes à des rayons espacés de 128 cm. À mesure
que le rayon de propagation grandit, les crêtes apparaissent en
succession puis s'atténuent. Entre deux fronts, le relief et le liseré
sont nuls. La crête la plus fine n'est pas dessinée en volume libre :
le cercle est l'intersection du train sphérique et du vrai matériau.

Le recul réel des sommets est plafonné à 43 cm, hors collision. Seules
les bandes actives des quatre parois reçoivent la grille 24 × 104
(14 976 sommets par portion au lieu de 13 824) ; les zones saines restent
des dalles simples. Le liseré suit la même peau au repos que le
déplacement. Les portes et les cibles gardent leur maillage et ne
reçoivent que le liseré surfacique ; une brique supprimée par le jeu
n'affiche pas un cercle flottant à sa place. L'origine, la raquette et
les ouvertures de jeu sont inchangées. En Confort aucun recul, liseré
d'impact ou autre mouvement n'est ajouté par ce lot.

## Recette reproductible

```sh
RICOCHEY_QA=1 bash source/ferro/construire.sh /tmp/ricochey-train
mkdir -p /tmp/front-actif
RICOCHEY_QA_CHOIX_VOL=voyage RICOCHEY_QA_CAPTURE_FRONT=lateral \
  RICOCHEY_QA_MESURE=oui RICOCHEY_QA_IMAGES=280 RICOCHEY_CAPTURES=/tmp/front-actif \
  /tmp/ricochey-train/Ricochey.app/Contents/MacOS/Ricochey --essai
```

Le banc part du vrai choix Voyage de l'accueil puis attend un événement
`WallBounce` latéral (axe X) que le jeu enregistre réellement. Le front
n'est photographié que si son origine correspond exactement à cet
événement. Aucune pose imposée, aucune source synthétique. Le premier
contact de référence est au pas 339, origine (384,08 ; −165,06 ; 1473,67).
Aux captures `Front-18.png` et `Front-22.png`, depuis le cockpit réel,
les arcs séparés se lisent sur le mur droit et le plafond. La
perspective et la jonction des surfaces coupent certaines portions de
cercle ; aucune image ronde en surimpression.

Relancer avec `RICOCHEY_QA_ONDE_MONO=oui` pour retrouver le profil
et le maillage du pilote 31, ou `RICOCHEY_QA_FX=confort` pour vérifier
le vrai rebond sans relief visible. Ne pas utiliser cette recette photo
pour conclure sur la cadence : l'écriture des PNG synchronise le GPU.
Le test C++ `ReliefParoi` vérifie les trois sommets, les deux creux, une
distance radiale égale en deux directions, le calme avant/après le front
et les pentes continues. Ce lot ne qualifie pas le rendu Windows.

Pour observer le même effet sur un support frontal, relancer avec
`RICOCHEY_QA_CAPTURE_FRONT=porte RICOCHEY_QA_MESURE=oui RICOCHEY_QA_IMAGES=420`. Le pas retenu
doit réellement porter le contact d'une porte et sa source contribuer
exactement au front photographié. La caméra reste celle du joueur ; le
sas ne reçoit aucun sommet ou trou supplémentaire.

## Finition à l'échelle de la matière

Le recul maximal tombe de 43 à 26 cm : le métal se plisse moins, mais
les trois crêtes restent bien séparées. La lueur se concentre au sommet
de chaque crête (quatrième puissance du profil à support compact), et
l'intensité dépend du matériau, de la normale et du joint sur la vraie
surface. Une surface perpendiculaire au tube lit une brillance plus
nette que le biseau ; aucune couche n'est ajoutée dans une ouverture.
Les liserés du sol et des rails sont également assourdis. Confort,
origine, rayons, raquette, collisions et visions restent inchangés.

Comparer au pilote 32 avec `RICOCHEY_QA_ONDE_FRANCHE=oui`. Le mode
`RICOCHEY_QA_CAPTURE_FRONT=ouverture RICOCHEY_QA_CHOIX_VOL=infini`
sélectionne côté QA la graine 7 en entrant réellement dans Infini et
attend le premier rebond sur une porte pourvue d'une ouverture. Les
dix poses rapportent les coordonnées et le contour de la découpe que
Metal reçoit, indépendamment de la brillance. Aucun impact ni obstacle
synthétique.
