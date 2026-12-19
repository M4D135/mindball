# Une onde, un point de contact

L'ancien reflet sur les rails d’Arcade ne connaissait que `z`. À un
même `z`, ses quatre coins s'éclairaient ensemble, même quand la bille
frappait très loin de certains d'entre eux. L'impression de carré venait
de ce deuxième signal ; ce n'était ni la physique ni la raquette.

Le reflet de choc sur le rail, la matière des obstacles et l'éclat des
parois lisent maintenant le même front tridimensionnel que le relief.
Un contact réel de bille donne une origine `(x,y,z)` unique. En avance
sur le front et après l'extinction, il ne se passe rien ; un rail proche
peut réagir bien avant l'autre. Le shader projette l'éclat sur le
support existant, sans dessiner de forme flottante. Le cercle initial
suit le plan qu'il rencontre ; par la suite le volume touche plafond,
sol et autres murs selon leurs distances au contact. Aux surfaces
déformées, le calcul de distance repart de la peau au repos, comme le
déplacement des sommets. La pulsation musicale des rails, la raquette,
les portes et la simulation restent inchangées. En Confort, aucun front
visuel.

## Vérification Mac

```sh
RICOCHEY_QA=1 bash source/ferro/construire.sh /tmp/ricochey-onde
mkdir -p /tmp/front-actif
RICOCHEY_QA_CHOIX_VOL=voyage RICOCHEY_QA_CAPTURE_FRONT=large \
  RICOCHEY_CAPTURES=/tmp/front-actif \
  /tmp/ricochey-onde/Ricochey.app/Contents/MacOS/Ricochey --essai
```

Le choix Voyage passe par le vrai pont. Le banc photographie huit
phases du premier contact solide à l'extinction. Aucun point
synthétique : le journal donne le pas de jeu et la position d'impact
produits par la partie. Avec `RICOCHEY_QA_ONDE_AXIALE=oui`, le shader
témoin rétablit l'ancien rail uniquement dans l'application QA.
`RICOCHEY_QA_FX=confort` conserve le contact physique sans onde ;
`RICOCHEY_QA_CAPTURE_FRONT=compact`, combiné à
`RICOCHEY_QA_MESURE=oui RICOCHEY_QA_IMAGES=420`, change le cadrage et
suit le premier événement natif `WallBounce` retenu.
Le test portable de relief vérifie que les coins de même `z` ne
réagissent pas ensemble et que deux points à même distance réagissent
pareil.
