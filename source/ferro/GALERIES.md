# Galeries vitrées FERRO

**Retirées du jeu normal.** Les galeries vitrées, y compris la serre, restent accessibles au banc visuel seulement ; aucun changement de portes, de collisions ou de sauvegarde.

Premier décor : **Bassin abyssal**. Après les huit premières sections
d’Infini, un seul bassin par groupe de onze sections. La graine déplace sa
position et varie la disposition des méduses. Le décor ne consomme aucun
tirage de la génération des obstacles ou des portes.

Les deux vitres ferment des cuves latérales en volume : parois arrière,
fonds, corniches et méduses bioluminescentes triangulées. Une méduse
compte 516 triangles ; le maillage est partagé et les sujets distants ne
sont pas émis. Le verre accroche l’éclairage du vaisseau sous incidence
rasante ; le fond reçoit des caustiques lentes. Il n’y a ni simulation
de fluide ni transparence par ordre de méduses. Confort immobilise les
méduses et le motif d’eau ; silhouettes et géométrie restent visibles.
Les objets ne sortent pas des cuves, même pendant leur faible animation ;
les règles et le volume de jeu sont conservés.

Le test `GalerieVitree` compte la géométrie, vérifie les marges sur trois
largeurs et franchit effectivement le bassin du secteur 9 dans Infini
(graine 27) sans boost depuis le secteur précédent jusqu’au suivant.
Le témoin sans vitres garde exactement les mêmes portes. En QA Metal,
`RICOCHEY_QA_POSE=bassin` place la caméra au même endroit et au même temps
dans cette vraie section, et `RICOCHEY_QA_BASSIN=non` remet les parois
ordinaires. Ajouter `RICOCHEY_CAPTURES` et, pour vérifier la version calme,
`RICOCHEY_QA_FX=confort`. Les captures figées ne valent pas une mesure de
cadence.

## Atelier magnétique

Après les treize premières sections d’Infini, un atelier par groupe de
onze sections (en plus du bassin ; les deux thèmes ne se chevauchent pas
et ne sont jamais adjacents). Les mêmes cuves vitrées accueillent une
machine originale : enroulement de cuivre, isolateurs en céramique, câble
de puissance, embase et deux contrepoids sur un axe indépendant. Ce sont
de vrais maillages, pas une texture de bobine ni une recoloration du
bassin. De loin, seuls les coffrages restent ; les instances de machines
sont limitées à 4 700 unités en profondeur (hors rayon du maillage).

L’axe oscille et les touches de cuivre répondent discrètement aux basses
du mix lorsqu'il y en a. En Confort, l'axe reste au repos et ces accents
gardent une intensité fixe. Aucun déplacement de caméra, aucune
incidence sur les collisions, aucun obstacle supplémentaire.

Recette locale : `RICOCHEY_QA_POSE=atelier` pour figer une vue Metal
du vrai secteur 15 (graine 27) ; même caméra avec
`RICOCHEY_QA_BASSIN=non` pour le témoin sans galerie, ou
`RICOCHEY_QA_FX=confort` pour la version calme. Le test portable traverse
le secteur et ses deux raccords, vérifie que les portes restent identiques
et borne le débattement des pièces derrière la vitre. Le port graphique
Windows n'est pas couvert par ce lot Mac.

Avec `RICOCHEY_QA_MESURE=oui`, cette même pose peut maintenant être
mesurée sans capture, au lieu de s'arrêter à la neuvième image.
`RICOCHEY_QA_IMAGES=420` donne 390 images après échauffement. Alterner
l’atelier et le témoin sur le même Mac sans autre test GPU ; cette
comparaison locale ne valide pas toute la cadence pendant un trajet.

Les bobines ont deux maillages opaques qui gardent axe, six tours et
enveloppe extérieure : pas de panneau ni changement de silhouette près
du vaisseau. Le niveau distant n'entre en service qu'à plus de 22 m et
lorsque l'écart de silhouette estimé est inférieur à 0,72 pixel. Les
objets et la collision ne sont ni intervertis ni modifiés. Le contrôle
`RICOCHEY_QA_LOD_ATELIER=non` garde tous les maillages détaillés pour
comparer précisément le LOD, à matériaux et caméra identiques.

## Arcade fantôme

Après les seize premières sections, une salle d'arcade désaffectée par
groupe de onze secteurs, jamais voisine de l'atelier ni du bassin. Les
bornes originales sont posées derrière la vitre, avec meuble, pupitre et
écran à tube courbe réellement maillés. Le phosphore trace des figures
abstraites (aucun logo, sprite ou modèle tiers) ; les reflets restent dans
le volume des écrans, qui s'immobilisent en Confort. Maximum six bornes
par paroi, avec exclusion de celles qui sont à plus de 4 470 unités du
début de la plage de visibilité (hors demi-profondeur). Un maillage commun
et une texture d'environnement déjà utilisée par le moteur ; pas de
caméra secondaire ni de rendu d'un mini-jeu.

Aucune modification de la physique, des portes et de la sauvegarde :
le choix de la salle est un drapeau cosmétique issu de la graine en
lecture, sans nouveau tirage. `RICOCHEY_QA_POSE=fantome` : comparaison
Metal au secteur 17, graine 27. `RICOCHEY_QA_BASSIN=non` : témoin sans
galerie ; `RICOCHEY_QA_FX=confort` : motifs figés.
`RICOCHEY_QA_CHOIX_VOL=infini RICOCHEY_QA_FANTOME_VOL=oui` active la recette
sans profil : clic natif sur « Infini », départ dans ce secteur et
vraie progression, sans avance forcée ni boost. Le test portable vérifie
également les deux raccords 16 → 17 → 18.
