# Virages du couloir : prototype géométrique FERRO

Objectif : que le vaisseau tourne réellement dans un tube en 3D, à gauche,
à droite, vers le haut ou vers le bas. Il ne s'agit pas de faire seulement
pivoter l'écran. **Le jeu ne comporte encore aucun virage activé.** Ce lot
ne change pas `Mac.mm`, les shaders, le rendu des scènes, ni la physique.

## Repère et unités

Le centre parcourt une abscisse curviligne `s` en centimètres. Un point du
repère transversal `(x,y)` devient
`centre(s) + droite(s)*x + haut(s)*y`. Le repère orthonormé est transporté
par la tangente, sans roulis ajouté. Le virage gauche/droite échange
droite/avant ; haut/bas échange haut/avant. Le changement d'orientation
suit le quintique `6u⁵ − 15u⁴ + 10u³` : tangente et courbure se raccordent
sans rupture, y compris si la prochaine section tourne sur l'autre axe.
Le moteur de tracé rejette un virage trop serré avant de l'ajouter :
dans le tube, la dérivée longitudinale reste au moins à 55 % de celle
du centre dans la direction du virage. L'angle maximum d'une pièce est
90° ; ça ne préjuge pas de l'angle confortable en jeu.

`Trajet::avancer` reprend le reliquat sans le perdre, vers l'avant ou
l'arrière, à travers un nombre quelconque de sections. Il renvoie le
reliquat non consommé aux bornes du tracé. L'inverse `local` exige une
section et une fenêtre déjà connues ; il ne devine jamais spontanément
sur quel étage d'un trajet replié se trouve la bille. Ce module n'établit
pas l'absence d'intersections entre des sections éloignées. Le test
construit une boucle à quatre quarts de tour qui a réellement deux
solutions au même point, et vérifie que chacune est retrouvée dans sa
propre fenêtre. Une carte intégrée devra exclure les recouvrements
non voulus, ou les séparer en altitude.

## Contrats à préserver lors de l'intégration

- `Partie::ProcessStageProgress` et les obstacles comparent
  `Travel + BallDepth` aux faces longitudinales et interpolent les
  coordonnées transverses **dans le repère du couloir**. Les collisions
  doivent rester dans ce repère; ne pas les remplacer par des plans
  fixes en Z mondial ni tourner les commandes souris/stick. La bille
  de simulation normalise Y dans le sens opposé au Y géométrique.
- Rendre par le même plongement le bord des murs, le damier, la porte,
  ses trous/épaisses surfaces et le centre de la bille. Découper les
  longues pièces à des subdivisions de s partagées (pas de grandes
  cordes qui traversent l'intérieur du virage). La caméra et son regard
  doivent venir des repères où ils se trouvent, éventuellement dans
  deux sections distinctes. Le reflet actuel sur un seul plan n'est pas
  une vérité pour un virage haut/bas.
- `AdvanceToStage` remet aujourd'hui `Travel` à zéro tout en conservant
  la balle. Dans les deux traces testées, en calculant le pas selon la
  vitesse juste avant le changement, il restait jusqu'à environ 3,7 cm :
  le banc récupère la vitesse de sortie (en cm/s) que `AdvanceToStage`
  préserve, et calcule exactement le même pas `vitesse * FixedDeltaSeconds`.
  Avant activation, découper le **balayage continu** de la bille et de la
  coque au raccord : traiter les surfaces des deux sections dans l'ordre
  du temps d'impact, consommer le reliquat sans nouvelle accélération, et
  publier un seul événement par contact. Vérifier effets et aperçu du sas avec
  un référentiel commun, notamment si la bille est déjà dans la section
  suivante alors que le vaisseau est encore dans la précédente. Le
  prototype n'a changé ni les compteurs ni la sauvegarde.
- Tester d'abord une pièce douce de 15–25° et une approche lisible, sans
  porte au point de courbure maximale. Il reste à qualifier le champ de
  vision, le contraste de la bille, Confort, les capsules, la cadence et
  la perception des transitions sur de vraies images. Aucun contour de
  vitrage n'est introduit.

## Qualification du prototype

La suite `test-TrajetCouloir` vérifie les quatre sens, repères orthonormés
et orientation droite/haut cohérente, toutes les bordures, largeur utile
strictement positive, dérivées et inversions avec tolérance en double,
rayon insuffisant rejeté, passages avant/arrière et avances multi-sections.
La même suite simule 180 s à 120 Hz via la vraie entrée `demarrerPresentation`
du moteur et son pilote normal, sans boost ni changement de collisions.
Elle projette les poses réelles de la bille dans le volume, puis retrouve
les coordonnées au moyen de l'inverse local.

| Format | Raccords réels | Portes | Contacts | Poses mondiales relues | Reste maximal estimé |
|---|---:|---:|---:|---:|---:|
| 1100×690 | 11 | 24 | 70 | 527 | 3,453 cm |
| 440×680 | 12 | 27 | 87 | 525 | 3,675 cm |

Ce n'est pas le test d'un Metal qui dessine des courbes : la Démo visible
reste sur l'axe d'origine. Le test montre que les coordonnées réelles du
moteur peuvent être projetées dans le tube sans toucher à la physique.

## Premier balayage de collision à travers un raccord, sans activation

`CollisionCouloir.hpp` prend deux morceaux du corridor (ou davantage) et
une commande de déplacement dans le repère du rail. Les objets utilisent
les structures réelles `FRicocheyStageData`, les mêmes centres adaptés au
monde et le même test d'ouverture que FERRO. On retourne le premier contact
par ordre de temps, indépendamment du secteur qui porte l'objet. La bille
(40 cm de rayon) peut toucher une face du secteur suivant alors que son
centre n'a pas franchi le raccord. La coque (18 cm) peut passer dans la
même ouverture lorsque la bille n'y passe pas. Coupe analytique des caisses
et des épaisseurs des portes, y compris au retour ; les bords d'une seule
ouverture convexe sont testés sur le segment réellement traversé. Deux
fronts au même instant ne créent pas un double événement. Le cap coque
conserve la marge existante de 2 cm avant contact ; un trajet libre garde
le budget de distance du pas, même s'il aboutit au-delà du raccord.

La recette `test-CollisionCouloir` donne un vrai pas à `FRicocheySimulation`,
alimente ensuite le balayage avec les positions obtenues, et vérifie
l'émission d'un seul `GateHit` et le rebond par les fonctions normales de
simulation. On vérifie aussi la coque en appliquant le cap à
`FRicocheySimulation::StepFixed`. Le pas qui prévoit le budget tourne sur
une **copie** dans ce banc seulement ; le vrai pas avance d'un tick et
consomme le cap une seule fois. La transition du prototype de tracé garde
le reste en section suivante dans un test indépendant.

**Non qualifié** : rendu et commandes d'une partie affichée, sauvegardes,
continuation réelle de `Partie::AdvanceStage`, collisions d'une bille
euclidienne contre des volumes courbes (le présent test garde le rayon de
jeu en coordonnées du rail), obstacles mobiles/inclinés/destructibles,
portes à plusieurs ouvertures, impacts latéraux complexes et extra-billes.
Un objet hors contrat est signalé, pas silencieusement traversé. Il reste
à brancher la continuation temporelle bille/coque dans `Partie` en utilisant
un seul cap moteur, puis à vérifier la vraie scène et les surfaces sur une
route de démonstration avant toute activation publique.

## Collision de caméra du couloir droit : correction distincte

Le rail de la caméra valide son axe neutre, puis anticipe un sas latéral.
Sur le build 28, ce décalage pouvait traverser la caisse placée entre l'œil
et le sas : la voie du sas était libre, mais l'axe interpolé devant la
caisse ne l'était pas. La correction revalide l'axe final à la profondeur
de l'œil et réduit le décalage au bord libre si nécessaire. Elle ne modifie
ni les commandes, ni l'avance du vaisseau, ni les rebonds de la bille.

La recette `test-CoqueDecalage` part d'une vraie simulation FERRO Episode 1
dans un secteur contrôlé, avec avance/turbo et des contacts réels, sans
`poseQA` ni passe-droit. Caisse et sas conservent leurs formes et leur
échelle. La caméra est échantillonnée en mode normal et Confort, y compris
entre les poses. Le build 28 compte 12 situations de traversée en paysage
et 12 en portrait ; le correctif n'en compte aucune. Les trajectoires
complètes et le score sont identiques (6 / 12 contacts ; 2 510 / 3 272
points). Les tests `Coque` existants gardent la relance d'une bille collée
et les arrêts devant une cloison entière.

Ce résultat concerne la caméra. Le cadre visible de la raquette
(demi-côté 105 cm, centré sur une entrée de contrôle indépendante) reste
distinct du rail de 18 cm. Certains sas authored font moins que son
diamètre. On ne peut pas appliquer cette taille à tous les sas sans
changer les déplacements ou rendre des sections infranchissables. Cette
recette n'annonce donc pas une nouvelle collision du cadre ni un
changement de physique de la bille.
