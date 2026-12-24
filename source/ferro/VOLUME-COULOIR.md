# Virages FERRO : banc de volume, pas un mode jouable

Le banc natif dessine quatre faces continues et de vrais sas extrudés au
même repère local (section droite, gauche, plafond, sol). Il remaillage les
quatre faces tous les 44 cm au plus, au lieu de plier leurs extrémités. Les
positions des deux sections adjacentes sont identiques au bit près à un
raccord, les normales des surfaces incurvées sont transformées par l'inverse
transposé du Jacobien. Les tangentes des portes sont transformées avec le
même repère à chaque sommet, y compris au fond du chambranle. Les repères
de référence ne roulent pas, et le pilote voit toute la section. Pas de
fenêtre, de galerie ni de masque trompeur, pas de simple rotation caméra.

QA Mac isolée : compiler `RICOCHEY_QA=1 source/ferro/construire.sh /tmp/volume`,
puis exécuter `RICOCHEY_QA_POSE=volume-courbe RICOCHEY_QA_FX=confort
RICOCHEY_CAPTURES=/tmp/capture /tmp/volume/Ricochey.app/Contents/MacOS/Ricochey --essai`.
Pour le témoin, remplacer par `volume-droit` (même caméra et ouverture, mêmes
commandes dessinateur). Variantes latérales ou verticales seules :
`volume-gauche`, `volume-droite`, `volume-haut`, `volume-bas`. Ce trajet artificiel ne remplace ni les coordonnées
de jeu ni la future trajectoire partagée. La branche de rendu n'existe pas
sans `RICOCHEY_QA`. Pas d'effets de caisse, de collisions ou de reflets
planaires vérifiés par cet écran.

## Périmètre d’un virage jouable

| Point | Actuellement | Pour un virage qualifié |
|---|---|---|
| `Scene.hpp::section/construire` | `s.Span` et `suivant()` décalent tout sur Z ; quatre plaques à x/y constants ; un cylindre d’objets en coordonnées écran-tunnel. | Accumuler une abscisse et un repère continus entre sections, choisir le même plan de couture pour toutes les faces et le raccord. Passer par un seul adaptateur du trajet partagé, rendre objets mobiles, billes, bonus et moteurs d'animation dans ce même repère. |
| `Portes.cpp::maillage`, cache `portesGPU` dans `Mac.mm` | Portes extrudées selon Z par géométrie locale. Cache partagé par contour, épaisseur et identifiant, pas par repère mondial. | Préserver le contour original ou le contour réellement animé ; le balayer aux repères d'entrée et de sortie. Garder les maillages locaux cachés puis transformer leur position et normale, ou donner au cache une révision du trajet. |
| `Jeu.metal::tunnel/surface` | Projection suivant +Z, proche/loin par différence de Z. Les matières utilisent `surfaceUV` en coordonnées monde droites, section identifiée par Z, y = altitude fixe du sol. | Transporter séparément position monde et coordonnées locales `(u,v,s)` ; UV/phase/fog restent en local, éclairage et normale en monde. Projeter avec une vue suivant la tangente, empêcher le demi-tour apparent. |
| `Mac.mm::rendre`, `ContactsSol` et `Jeu.metal` | Miroir de sol plan (y fixe), moitié basse et scissor fixes ; empreintes, brume et restitution du reflet bâties sur cette hypothèse. | Pas de passe miroir plane globale dans une pente. Tester d'abord réflexion d'environnement et approximation coût borné ; refaire contacts et ombres en coordonnées locales. |
| `ReliefParoi.hpp`, `Effets.hpp`, `Jeu.metal` | Effet d’impact limité à des plaques, rails et plafonds à axes constants. Plusieurs ondes en position monde + profondeur calculée par profil de plaque. | Échantillonner le front causal sur peau courbe, conserver sa source unique, pas de propagation à travers une autre branche proche en espace monde. Recalculer les dérivées et joindre les appuis au même anneau. |
| `Partie.cpp`, `RicocheySimulation`, `AutoPilotBrain` | Vue sécurisée, pose, obstacles, portes, bille et balayage de caméra partagent un espace local droit ; la démo anticipe à partir de Travel. | Garder des collisions en coordonnées de section cohérentes (ou passer à une physique mondiale qualifiée) ; intégrer entrée et sortie, trajectoires caméra/bille, rectangles/découpes, fin de section et reprises sans saut. Aucun contournement par la démo. |
| `Mac.mm`, `CockpitMetal`, `Composition.metal` | Marquages et distorsions écran, plaque cockpit projetée à partir d'une vue orientée Z. | Laisser HUD et cockpit en espace caméra, reprojeter ancrages à partir du monde courbe ; verrouiller la stabilité de Confort et la lisibilité de l’ouverture. |
| Windows et cibles plus petites | Le banc n’est pas branché à leur entrée. | Reporter l’adaptateur et mesurer sur la vraie cible, puis tester angles ultralarges, faible cadence, boosts, démo et partie entière. |

Première barrière : stabilité des deux côtés des coutures, courbure limitée
par le demi-gabarit pour empêcher le retournement du tube, mêmes repères
pour l’ouverture, les collisions et la caméra ; pas de publication de ce QA.

## Recette du banc

Le Mac dessine le témoin et les cinq variantes en 1 376 × 774, en Confort,
avec exactement la même caméra fixe et les mêmes matériaux. Voir le chemin
courbé dans l'encadrement, pas une caméra qui tourne : par rapport au témoin,
22,3 % / 23,6 % des pixels changent d'au moins 16 niveaux sur un canal
(gauche / droite), 7,3 % / 6,8 % (haut / bas), et 23,9 % dans le virage
combiné. Ce n'est pas une mesure de cadence.

Le test porte sur 540 sommets de porte, les orientations des triangles,
les quatre faces sans fente, les normales continues au joint et les deux
sens de chacun des axes. Il ne valide pas les collisions 3D, la bille en vol
dans un virage ni la caméra en mouvement.

## Pilote mobile sur le trajet commun

Le banc utilise désormais directement `TrajetCouloir.hpp`. Adaptation de
convention seulement : le haut du trajet (Y+) devient le haut de l’écran
FERRO (Y−). La caméra, la raquette et les deux billes reçoivent le même
repère échantillonné que le tube. La vitesse caméra est de 500 cm/s selon
l’horloge de l’app (pas de boost ni changement de focale). La vue suit la
tangente du couloir à travers une gauche puis une montée, avec de vraies
sections droites intermédiaires. Les billes sont des repères peints par le
moteur à des poses scénarisées, **pas** des trajectoires ni des contacts
prouvés. Le cockpit et le HUD restent en repère caméra.

Le damier de six colonnes possède des UV locales (largeur x, arc s) à
chaque sommet du sol. Les mêmes valeurs se retrouvent au joint à l’unité
flottante près, avec un changement réel des positions/normales en XZ
dans le virage puis en Y dans la montée. Les lignes du damier restent
attachées aux parois, même avant le sas. Un fond plein bouche le bout de
la scène témoin. La passe de reflet au sol plane reste exclue de ce banc.

Utiliser `RICOCHEY_QA_POSE=volume-mobile` (1376 × 774) ou
`volume-mobile-compact` (440 × 680), avec les mêmes commandes de capture
que ci-dessus. Il y a huit captures numérotées prises pendant le mouvement.
`volume-mobile-gauche` et `volume-mobile-haut` isolent un des axes.
Le shader de vue transportée n’est compilé pendant l’exécution Metal que
si l’option QA correspondante est active. Aucun accès aux sauvegardes joueur.

## Bille libre : règle « droite dans le monde »

Le rendu `volume-mobile` ne vérifie pas cette règle : dans `Mac.mm`, le
banc projette ses billes de démonstration le long de la courbe. De même,
`CollisionCouloir.hpp::balayer` suit un segment dans **(x local, y local,
arc s)**. C'est utile pour approcher la coque pilotée, mais la droite locale
devient une courbe dans le monde. Dans un vrai `StepFixed` sans renvoi,
l'ancienne bille reste à x=0, y=0, z=1946,67 cm ; lui appliquer seulement
le nouveau repère ferait déjà dévier cette bille de 107,85 cm à droite.

Le test CPU `BilleMonde` (inclus dans `source/ferro/tester.sh`) rejoue les
quatre directions sans tracer la trajectoire sur le rail. Pendant le vol
libre en cm, `P(t)=P0+V0*t`. Le premier contact sphère/triangle est trouvé
sur les faces, arêtes et sommets de la peau et du sas extraits de
`VolumeCouloir.hpp`. Pas d'échantillonnage seul des extrémités, pas de
collision contre la boîte englobante : elle sert juste à ignorer les
triangles éloignés. Les murs de gauche/droite frappent après 1,9686 s, ceux
de montée/descente après 3,7066 s ; mêmes points en un long segment ou à
120 Hz. Le sas de 108 cm au raccord est testé dans les deux sens, avec
ouverture libre et impasse matérielle. Une brique non convexe, vraiment
transportée par le repère du niveau, est testée au contact et sur deux
passages libres. Le rebond spéculaire sert d'oracle géométrique : la vitesse
repart de la vraie normale pour consommer le reste du pas sans double
frappe. Ce n'est pas une nouvelle loi de renvoi en production.

Pour activer un jour cette règle, les endroits à séparer sont précis :

1. **État.** `FRicocheySimulation::StepFixed`, les extras et le retour
   raquette supposent `BallDepth` relatif à la coque et une avance selon Z.
   Une bille libre courbe réclame position et vitesse **mondiales** ; s
   et le repère restent des coordonnées auxiliaires de navette, d'index
   de secteur et d'objets attachés. Une bille collée et le service
   emploient au contraire le vrai repère instantané de la raquette.
2. **Contacts et raccord.** `Partie.cpp` résout aujourd'hui le retour
   longitudinal via `ResolveGateLongitudinalHit` et promeut l'aperçu avec
   `AdvanceToStage`. Il faut un test monde continu pour sas/obstacle/raquette
   mobiles, un ordre d'événements unique par temps du contact, et
   continuer le reliquat. La promotion du secteur ne doit pas recaler une
   bille au point (x,y) du nouveau repère ni tourner sa vitesse libre.
   Gérer source sonore, bonus, départ masqué, Multi et reprise séparément.
3. **Rendu/pilotage.** `Scene.hpp`/transformation du shader et caméra
   conservent le repère local pour les parois, matériaux, sas, volumes
   d'obstacles et projections. Une bille en vol doit en revanche être
   dessinée à sa position monde, jamais repassée à travers `placer`. Le
   pilote doit estimer ses futurs vrais contacts, pas présumer que le
   virage emporte latéralement la bille. L'Infini et sa Démo doivent être
   qualifiés par des commandes légitimes sur le même moteur.

Le banc couvre des triangles **immobiles pendant le pas**, un départ
sans pénétration, des contacts isolés, et le maillage CPU témoin (pas le
tube analytique ni son rendu d'ombrage). Ne démontre pas des surfaces
mobiles, collisions multiples, départ dans la matière, vraie raquette
mobile, restitution de jeu, cadence GPU, jouabilité complète ou miroir
courbe. Aucun rendu ni mode joueur n'est activé par ce test.

## Défi QA partiel, avec commandes

`ChallengerVirages` démarre réellement du pont avec la bille tenue, reçoit
`FRicocheyInputFrame`, avance et vise, puis libère la bille selon le repère
physique de la raquette. Le même volume QA et les cinq sas partagent
`ouvertureBanc` avec le rendu existant. Les positions et vitesses de la
bille en vol restent en monde. Le premier impact matériel est ordonné
avec celui de la raquette ; il reste un seul budget de 1/120 s. Tenir la
commande de service lors d'un vrai retour sur la face déclenche la prise ;
la relâcher puis la presser remet en jeu, sans rejoindre artificiellement
le centre. Rater la plaque constitue une fin d'essai.

Le défi vérifie une relance depuis chacun des quatre virages, un premier
vrai choc avec des centaines de pas droits, une avance en vol sur une
portion sans rotation (navette et raquette translatées, bille inchangée),
et un aller-retour, une capture puis une relance. Dans ce premier jalon, la raquette recevait des commandes latérales
pendant le vol ; l'avance qui aurait tourné la plaque était retenue
plutôt que supposée sûre. La suite ci-dessous remplace cette limite
dans le défi uniquement, pas dans le contrôle du jeu final.

On peut donner des commandes au même exécutable CPU, sans lancer l'app :
`test-ChallengerVirages --commandes gauche` (ou droite/haut/bas/droit),
puis une ligne par pas `x y avancer servir/attraper`. Les axes vont de
−1 à 1, les deux derniers champs valent 0 ou 1. Par exemple, plusieurs
centaines de lignes `0 0 1 0` avancent bille tenue, puis `0 0 0 1`
libère la bille. L'exécutable imprime la position, la vitesse et les
contacts. Il ne conduit pas automatiquement et ne touche aucun profil.
Ce défi est un point de départ pour le vrai adaptateur moteur, non un
mode livré ni un test Metal/D3D.

### Suite du défi : avancer aussi dans le virage pendant le vol

Le blocage de l'avance en vol décrit au jalon précédent a été retiré du
défi CPU seulement. Chaque instant du pas obtient sa pose exacte du
trajet : l'arc évolue en continu et les axes de raquette sont interpolés
sur ce repère. Le test utilise la distance du centre de la bille au
rectangle orienté, avec son vrai rayon, et une borne majorante calculée
sur chaque pas : vitesse de bille, translation et courbure du repère
(majorant analytique du profil 15/8), rayon maximal du rectangle et
déplacement latéral. Une branche ne peut être écartée qu'en prouvant
que sa distance reste libre. Une prise ou un renvoi exige une vraie
entrée dans le volume balayé. En cas d'incertitude numérique ou de
budget dépassé, le pas est annulé : pas de bille qui traverse la plaque
par défaut et pas de mouvement forcé. Le pas d'impact utilise le point et
la normale à son heure, puis le reste du pas. Le rebond du banc utilise
la vitesse locale du point de plaque ; aucun changement de vitesse sur
les pas libres. Le contact séparant normal est écarté par une borne
inférieure de dérivée par rapport au plan, pas par un délai arbitraire.

Exemple vérifié : au tournant à gauche, avec le même départ et la même
avance, visée centrée = 217 pas de vol libre pendant la rotation, puis
prise à 4,321248 ms au cours du pas ; visée décentrée = 131 pas libres
en rotation, aucune prise et une vraie sortie. La même approche sans
commande de prise produit un seul renvoi et consomme le reliquat sans
événement au pas suivant. Cas géométrique de coin : extrémités libres,
contact à 2,522512 ms, confirmé indépendamment par les 65 536
sous-intervalles à [2,522405, 2,522532] ms ; la ligne voisine est libre.
Aucune activation publique. La raquette du défi reste une plaque mince
à face utile unique, le pavillon de navette est borné conservativement,
et les sas et obstacles mobiles en mouvement propre ne sont pas encore
qualifiés. Pas de garantie pour une bille déjà pénétrante, un contact
tangent persistant ou un passage complet du jeu final.

### Entrée de l'application native, isolée du jeu

Compiler avec `RICOCHEY_QA=1 source/ferro/construire.sh /tmp/defi-virages`,
puis, depuis le binaire d'essai et jamais le binaire de distribution :

```sh
RICOCHEY_QA_DEFI_VOLUME=gauche /tmp/defi-virages/Ricochey.app/Contents/MacOS/Ricochey --essai
```

Directions disponibles : gauche, droite, haut, bas et droit. Espace ou
clic gauche : avancer. Entrée ou clic droit : servir ou tenir pour prendre
une balle sur un vrai retour. Souris/flèches : viser. Échap : pause et
reprise. R : repartir du début du défi. Le décor et les sas sont ceux du
banc existant. L'œil reçoit son repère exact, la raquette le sien, et le
centre de la bille reçu par Metal est le vrai XYZ mondial, avec un repère
identité pour la sphère, jamais un retour à (x,y,s). Les rafraîchissements
du viewport n'altèrent pas la géométrie physique du défi (414×260 cm).

En recette seulement : ajouter `RICOCHEY_QA_HORS_ECRAN=oui` et
`RICOCHEY_QA_DEFI_RECETTE=prise` (ou `rate`; dans les quatre directions).
La recette envoie de vrais événements souris/clavier aux mêmes méthodes
de la vue que les commandes manuelles. Elle vérifie suspension/reprise,
centre mondial au shader Metal, vraie prise ou vrai raté, absence de
profil et terminaison des trames. Ajouter `RICOCHEY_CAPTURES` dans un
dossier d'essai pour des lectures de texture. Aucun accès au profil ni
à l'audio, aucun mode ajouté au produit. La fenêtre opt-in reste un
défi partiel, pas une version du Voyage : pas de bonus, score ou portes
animées en rotation supplémentaire, et aucun raccord à un profil réel.


Recettes quatre sens : commandes strictement identiques au témoin CPU,
incluant 840 pas d'avance tenue avant le service en montée/descente. La
prise survient au pas 351 à gauche/droite et 1232 en haut/bas ; les sorties
sont 403 / 401 / 1286 / 1286. Décentrer suscite une vraie sortie à commandes
égales jusqu'à l'armement. Le contrôle vérifie tick/temps de chaque
événement contre le témoin et exige de vrais pas de vol libre avec une
raquette en rotation, pas une simple vérification du signe. Les centres
monde des primitives envoyées à Metal sont arrondis en float : la borne
par image est la norme des trois demi-ULP, augmentée uniquement du
résidu de calcul du repère en double. Les quatre directions passent par
les mêmes surfaces, sas et repères que la pose FERRO existante.

### Qualification isolée : ascenseur réel au milieu d'un raccord

Le banc `SasMobileVirage` reprend la porte `derive-ascenseur` du
quatrième secteur de la vraie Dérive (graine 0x47731). Il conserve le
contour original, 145,869 cm d'épaisseur et la loi de l'ouverture
verticale existante (`EffectiveOpening`). **Seul son placement** dans le
volume témoin est adapté : la dalle chevauche la couture à l'arc 900
cm. Le vrai maillage FERRO est recalculé à la phase interrogée et
transformé par les deux repères. Ce n'est pas un niveau Dérive modifié.

Chaque requête évalue la distance entre le centre mondial et les
triangles matériels (faces, arêtes, sommets). Une borne basée sur la
vitesse de la bille et la vitesse maximale du déplacement vertical de
l'ouverture permet d'écarter les intervalles réellement libres. Un
impact doit être encadré par du libre et un recouvrement mesuré ; une
phase entre les images n'est pas déduite des seules poses extrêmes.
Les résultats ambigus (arrondi flottant, borne temporelle trop large
ou budget épuisé) restent explicitement indécidables. La borne ne
couvre qu'un rectangle interne à l'ascenseur, vertical, sans rotation,
sans casse et sans clipping du contour, pas des vantaux quelconques.

Le même tir passe sans changement quand l'ascenseur ouvre, mais touche
le linteau quand il est fermé, et un tir voisin frôle sans heurter. La
fermeture en mouvement attrape réellement le bord au milieu de la dalle :
centre à z=900,0001 cm, t=5,877123117 s (relecture à 8192 subdivisions du
pas : [5,877122570, 5,877123588] s). Deux extrémités libres n'annulent
donc pas le choc. Le témoin en 30 pas n'a qu'un seul impact, avec le
même point que le segment long, et traverse la couture une fois. Le
reste du pas est consommé après réflexion relative à la lèvre mobile ;
le test démontre la séparation sur ce cas central, sans distance de
grâce ni décalage caché.

Aucun câblage dans le défi, aucun effet de jeu, rendu ou capacité de
franchissement annoncés pour une autre porte. Avant intégration,
mutualiser le maillage temporel avec le rendu, ordonner les contacts
simultanés avec les murs et la raquette, éliminer les goulots de coût
et certifier le modèle pour plusieurs variantes ou laisser hors
périmètre celles qui ne passent pas.

### Ascenseur facultatif dans le vrai banc Metal

`RICOCHEY_QA_DEFI_VOLUME=gauche RICOCHEY_QA_ASCENSEUR_VOLUME=libre`
(ou `ferme` / `fermeture`) et `--essai` activent une version indépendante
du défi. Seul le premier sas statique est retiré, du dessin **et** des
collisions ; l'ascenseur partagé le remplace sur les mêmes deux repères.
Le vrai contour découle de la même fonction de maillage dans Metal et
dans le balayage CPU. La phase est `origine + tick / 120` au rendu ; le
choc évalué dans le même tick utilise cette origine et son temps
fractionnaire exact. Aucun effet de vitesse de navette n'entre dans la
bille en vol. Dans cette seule variante, la navette est retenue en amont :
le passage de la coque et la raquette à travers le mécanisme mobile
n'ont pas été qualifiés.

Pour la preuve native, ajouter `RICOCHEY_QA_HORS_ECRAN=oui` et
`RICOCHEY_QA_ASCENSEUR_RECETTE=oui`. Les trois essais envoient les **mêmes
NSEvent** ; seule l'origine de phase change. Les 68 pas d'avance tenue,
le service au pas 69 et la visée latérale après le service sont vérifiés
contre `AscenseurDefi`. Libre : ni choc ni fantôme, z 1153,333 cm.
Fermé : un seul vrai impact au pas 77 à la face, puis sortie 99.
Fermeture : impact à z 900,000063 au pas 89 et continuation en z,
sans choc statique ni doublon. Une capture du pas 74 permet de comparer
la lèvre visible à caméra et commandes identiques avec
`RICOCHEY_CAPTURES`. Ce lot n'active ni les doubles portes ni d'autres
obstacles mobiles et ne qualifie aucune version de distribution.

### Preuve CPU de passage pour la navette et sa raquette

`AscenseurNavette` ne change pas la variante native précédente : son
blocage amont reste en place. Ce banc isolé prend le même ascenseur
mobile, les mêmes triangles et le même temps que `AscenseurDefi`.
Il représente la coque de sécurité par le rayon FERRO de 18 cm à
l'œil, et la raquette par son vrai volume orienté de 210×210×8 cm
à l'arc de la raquette. Le volume dessiné intégral de la navette
et les ailes ne sont pas un nouveau collider affirmé ici.

Le test de séparation triangle/boîte orientée emploie les axes
séparateurs de la boîte et du triangle, y compris les axes
arête-arête. Une marge calculée à la pose médiane ne rejette
l'intervalle que si elle excède le mouvement maximal possible des
deux corps. Le rectangle n'est pas remplacé par une boule ou une
enveloppe exagérée. L'heure de première intersection est bornée
par une pose encore libre et une pose pénétrante réellement
contrôlée. Une vérification qui ne tranche pas renvoie un état
indécidable et ne fait avancer personne.

Avec les mêmes commandes à x constant/y=-80, la phase ouverte
laisse passer la raquette puis la coque jusqu'à s1015 cm. La phase
fermée arrête le nez de la raquette à z827,064046 cm, avant le vrai
bord z827,065369 cm ; le témoin suivant est bien dans la matière.
Ce dernier essai ne prétend pas heurter la coque centrée : c'est
la raquette qui est trop haute pour le trou à cette phase. Le
même tir indépendant de 150 pas passe sans rebond dans les deux
phases ; renvoi physique de navette et renvoi de bille ne sont
pas confondus. La fermeture sur un plateau déjà immobile dans la
dalle signale séparément un pincement, après relecture fine :
[5,759160414, 5,759220839] s, intersection à l'intérieur de
[5,759173842, 5,759200698] s. La pose retournée est le dernier état
libre certifié et le banc **n'exécute pas la phase suivante** sur
cette navette. Un départ déjà pénétrant est refusé.

Ce n'est pas une stratégie pour sortir d'un vrai pincement :
il reste à décider blocage, avertissement ou retrait, à faire
continuer l'horloge de jeu de manière cohérente, et à ordonner
avec collisions du reste du tunnel et de la raquette. Aucune
variante Windows/Mac publique, règle de renvoi ou publication
n'est introduite par ce banc.

#### Réponse minimale du banc : distinguer bord et pincement

La politique de test `Tentative` ne réutilise pas les événements de la
bille. Un bord devant la navette bloque au dernier état libre et ne
déclenche qu'un seul signal : maintenir la commande ne « retape » pas
la porte. Relâcher permet un nouvel essai. Le cas témoin attend une vraie
réouverture et franchit ensuite toute la dalle sous la nouvelle commande.
Si le linteau au contraire attrape le plateau arrêté à l'intérieur, le
corps de navette est perdu au premier intervalle d'intersection prouvé.
Sa dernière pose libre reste en diagnostic, sans réapparition automatique.
Le défi natif n'adopte pas encore ces effets, états ou commandes.

Le scénario a réellement fait entrer le plateau avant de s'arrêter :
première perte à 5,759219391 s (borne haute de la preuve), un seul
signal malgré le maintien après la perte. La bille indépendante reste
sur sa trajectoire mondiale originale pendant l'intégralité des 560 pas,
horloge comprise. Une demande indécidable suspend explicitement le
corps au lieu de déclarer un passage réussi. Il reste à raccorder cette
politique de perte ou une manœuvre de dégagement au vrai jeu, à décider
du statut de la navette/partie après perte et à qualifier les interactions
simultanées ailleurs qu'à cette porte.

### Recette native coque/raquette à l'ascenseur

Variante isolée et exclusivement hors écran : dans un même binaire QA,
`RICOCHEY_QA_HORS_ECRAN=oui RICOCHEY_QA_DEFI_VOLUME=gauche
RICOCHEY_QA_NAVETTE_VOLUME=ouvert` (ou `ferme` / `pince`) avec
`--essai`. Ne pas empiler la recette `RICOCHEY_QA_ASCENSEUR_VOLUME`.
Les entrées viennent de vrais NSEvent et sont comparées au contrat
`NavetteVolumeNatif` testé en CPU. L'essai garde la première branche
d'ascenseur et le prochain sas hors du domaine de la coque : ce n'est
pas une circulation native dans tout le tunnel.

Ouvert : ces commandes font passer raquette puis coque dans l'ascenseur
réel. Fermé : les mêmes commandes s'arrêtent au contact à t106, un seul
signal sous maintien de l'avance. Pincement : le vaisseau s'immobilise
à la commande au milieu de l'ascenseur, puis disparaît une fois à
t272 ; aucun sauvetage généralisé ni réapparition ajoutés. Pendant les
300 pas, le projectile et ses deux impacts distants sont exactement
les mêmes dans les trois témoins CPU, avec 28 pas au-delà de la perte.
La recette Metal vérifie aussi la position et la vitesse à l'événement
et dessine la bille dans le monde lorsque le vaisseau n'est plus là.
Le partage de l'horloge de l'ascenseur est celui déjà qualifié par
`AscenseurDefi`; l'ancien sas statique reste absent. Aucun profil.

Le banc ne couvre pas les retours capturés par la raquette dans cette
variante d'essai, les portes doubles, le jeu de bout en bout, ou un
recouvrement du paraître de toutes les ailes du vaisseau. Il ne présente
ni fenêtre de jeu public ni nouveau mode prêt à livrer.

### Parcours court et complet, en CPU seulement

Le banc `ParcoursVolume` utilise le défi natif existant en mode combiné
(gauche puis montée), les cinq vrais sas fixes du volume et le
butoir final. Arrivée du défi : arc 6000 cm, après le cinquième sas
mais avant le butoir sûr. Ce repère termine un **défi QA**, pas le Voyage
ni l'Infini. Le sas mobile qualifié par les tests séparés n'est pas
superposé à ce parcours fixe.

1. Un service réel puis une visée volontairement décentrée et sans
   avance produit un seul vrai raté au pas 521. La tentative est
   terminée. Le redépart doit être demandé explicitement et repart du
   pont d'origine, pas d'un état volé en cours de jeu. Un état
   géométrique ambigu n'est jamais déclaré un simple raté rachetable.
2. En repartant réellement du même point, les seules commandes sont
   avance, visée et service/prise. Le joueur de test estime une cible
   de renvoi en extrapolant la ligne mondiale — il ne connaît pas
   les prochains chocs. Arrivée en 1500 pas (12,5 s simulées), arc
   6001,448873 cm, cinq sas, quatre raccords, trois services au total,
   trois prises et seize contacts matériels. La bille est libre aux
   quatre raccords ; 1396 pas sans contact conservent exactement sa
   vitesse mondiale. Les dimensions et la vitesse ne sont pas
   assouplies pour aider ce pilote.
3. Chaque intervalle de mouvement du véritable corps de sécurité et
   de la raquette est certifié sans chevauchement contre les triangles
   des quatre parois, du butoir et des cinq sas. Il y a 1500
   certificats de séparation, pas seulement 1500 poses sans
   chevauchement. Le rejeu des commandes enregistrées reproduit
   exactement les mêmes états et événements de contact, sans pilote
   ni traitement spécial aux raccords.

Avec `RICOCHEY_QA_TRACE_PARCOURS_VOLUME=/tmp/ordres-volume.txt`, le test
sauve seulement les commandes légales. L'exécutable CPU
`test-ParcoursVolume --rejouer /tmp/ordres-volume.txt` relit ces
commandes à partir du vrai départ. Aucun lien au profil utilisateur.

Avant une intégration à Voyage/Infini il reste : définir les vraies fins
de secteurs, transitions longues, les quatre sens combinables au fil
d'une génération, le budget de calcul en natif, les objets ou portes
mobiles non certifiés dans cette même course, vraies collisions de navette
et de la raquette en rotation, les vies/service/extra-billes et pouvoirs,
la reprise avec version et la couverture chez le joueur. Pas de nouveau
rendu natif, GPU, comportement public ni modification Windows dans ce lot.
