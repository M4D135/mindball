# Ricochey : Arcade Prisme

Le clin d'œil doit se comprendre par le geste. Pas de personnages, logos,
musiques, sprites, labyrinthes, pièces ou niveaux repris. L'habillage,
les noms et les sons restent propres à Ricochey.

| Référence | Ce qu'on reconnaît | Proposition Ricochey, à prototyper séparément |
| --- | --- | --- |
| [Tetris](https://tetris.com/about) | La satisfaction d'une rangée complète qui disparaît. | **Effacement 6** : six segments à allumer avec la bille. Une ligne complète se replie dans la paroi et ouvre un passage bonus. Pas de tétrominos : segments obliques sur le pourtour d'un tunnel. |
| [Arkanoid et Space Invaders, chez Taito](https://spaceinvaders.square-enix-games.com/games/arkanoid-vs-space-invaders) | Casser, attraper le bonus, relancer autrement. | **Bris de prisme** : briques translucides qui libèrent des capsules. Choisir entre une nouvelle bille et une ouverture plus large. Le multi existe déjà ; ce qui manque est le choix lisible et une salle construite autour de lui. |
| [Space Invaders](https://www.taito.co.jp/en/steam/sie/help) | Une formation avance et change le rythme. | **Essaim** : des blocs optiques en quinconce, pas des aliens. Quand la bille brise le noyau, les rangées se décalent de façon prévisible et dégagent un passage. |
| [Pac-Man](https://pacman.com/en/character/) | Un bonus inverse le rapport chasseur/proie. | **Inversion** : les drones qui barraient le passage se replient. Pendant quelques secondes, les toucher prolonge le combo. Leur silhouette change : l'information n'est pas que dans la couleur. |
| [Donkey Kong](https://www.nintendo.com/fr-fr/Jeux/Arcade/Donkey-Kong-Original-Edition-918598.html) | Les obstacles roulent, se lisent avant de t'atteindre et changent de voie. | **Fonderie** : anneaux de métal qui roulent dans des gouttières latérales avant de traverser. Le sol les annonce par leur ombre et un bruit original. |
| [Super Mario Bros. Wonder](https://www.nintendo.com/us/whatsnew/experience-the-unexpected-in-super-mario-bros-wonder-gameplay-presentation/) | Un objet rare transforme une séquence familière. | **Porte impossible** : après un enchaînement réussi, une alcôve se déplie et offre une toute petite salle où le tunnel devient un kaléidoscope. Aucune modification des collisions de la campagne de référence. |
| [Sonic et le boost](https://manual.sega.jp/sonicfrontiers/switch2/en/) | Le plaisir de garder de la vitesse sur une bonne trajectoire. | **Courant** : le boost étire la matière et le reflet. Dans un défi séparé, garder une ligne régulière alimente brièvement le courant, qui mène à un embranchement plus risqué. |

## Ce qui tourne localement

- **Prisme 3D** : le boost froisse le métal, anime des filets le long de la
  coque et fait onduler le reflet du sol. La collision et la projection
  de la bille, des portes et de la raquette ne sont pas déformées.
- **Quatre familles de bonus** : prisme, rangée, doubles orbites et courant.
  Les vrais événements de bonus commandent les effets ; une rangée visuelle
  accompagnant x2 ne constitue pas encore un puzzle ni un passage à débloquer.
- Les cadres sont des objets de décor dans le monde et dans le miroir, pas
  du HUD. Les effets décroissent en 1,15 s, sans flash plein écran. Le mode
  confort désactive les nouvelles distorsions et les cadres. La
  [photosensibilité](https://learn.microsoft.com/fr-fr/xbox/accessibility/xbox-accessibility-guidelines/118)
  doit encore être qualifiée avec des séquences en mouvement ; ne pas
  présenter le mode comme un label ou un résultat d'audit.

## Ordre d'intégration

1. **Effacement 6** dans une chambre arcade à part, très courte : une seule
   règle, une ligne complétée, un passage. Mesurer si elle se comprend sans
   texte et si la bille reste lisible avec les effets.
2. **Inversion** puis **Essaim**, avec indication visuelle et sonore
   originale. L'enchaînement doit se distinguer sans le nom de la référence.
3. **Fonderie**, **Porte impossible** et routes de boost. Construire une
   progression qui révèle ces idées à des moments distincts, au lieu de
   toutes les activer à la première minute. Des salles courtes rejouables,
   un choix de trajectoire et des secrets à découvrir ; pas de récompense
   aléatoire nécessaire pour finir le parcours.

Tests de qualification : rejouer les mêmes commandes, comparer la
simulation, garder la cadence et le profil confort ; actualiser le test
de traversée avant toute diffusion.

## Faire du mode sans fin un voyage

Le mode sans fin existant reste le socle, mais au lieu d'empiler des
bonus, alterner visite, montée, surprise et respiration. Une traversée
courte introduit une règle reconnaissable : salle d'effacement, essaim,
inversion, fonderie, puis combinaison inédite de deux règles. Après
chaque chapitre, branche sûre ou courte route risquée. Les salles,
motifs, tempos et palettes s'enchaînent à partir d'une graine
rejouable ; pas de difficulté infinie ni de hausse continue des flashs.
Prévoir un index de ce qu'on a découvert, des variantes rares et des
reprises entre chapitres, sans forcer à jouer plus longtemps pour
conserver ce qu'on a gagné. Aucun de ces nouveaux chapitres n'est
encore activé par le prototype visuel.

### Composition écran

Le métal et les reflets sont déformés dans le décor 3D. À l'écran,
la réfraction et les franges colorées déforment seulement la couche
optique périphérique. Les points et fins anneaux « quantiques »
dérivent continûment ; ni le centre ni la bille ne reçoivent la nouvelle
couche. Le HUD est composé après. *Confort* désactive entièrement
la distorsion et les particules de cette passe. Préview QA :
`RICOCHEY_QA_ARCADE=boost|rangee|orbites|prisme`, témoin d'écran
`RICOCHEY_QA_ECRAN=non`. Le stress QA garde exactement les mêmes
entrées de boost et déclenche les quatre familles sur le même trajet.

## Direction retenue : le vaisseau, pas un parc à thème rétro

Référence première : [The Light Corridor, Infogrames (Amiga)](https://www.igdb.com/games/the-light-corridor/presskit)
et les captures de référence du dépôt. Le joueur suit une bille
métallique avec une raquette dans un corridor en perspective ; les
formes des ouvertures se lisent immédiatement, même en silhouette.
Aucune de nos idées d'hommage ne doit remplacer cette boucle.

Les années 80 sont **la technologie du vaisseau**. Un écran est
cathodique parce qu'il affiche la pression du sas ; une cartouche de
données a un bord d'étiquette usé, mais n'est pas une cassette de film
suspendue en décor. Les traits lumineux sont des conduits et des
guides de quai : le monde numérique de
[TRON](https://movies.disney.com/TRON) est une référence de contraste
et de mise en lumière, pas un modèle de costumes ou de véhicules.
Palette bleu acier dans les lieux calmes, ambre des systèmes à
surveiller, cyan de fonctionnement et couleurs du prisme réservées
aux surprises du voyage. On garde des silences visuels avant les
emballements. Côté audio, l'arrangement existant ajoute des couches
selon la progression, en soutien ; la demande porte d'abord sur
l'identité visuelle, pas sur le pastiche d'un thème musical.

**Premier sas : Effacement 6.** Six cibles fragiles en rangée,
une bille et une raquette normales. Tant que des cibles restent,
on se place sur un plateau avant la porte pour continuer les rebonds.
La dernière cible déclenche l'ouverture mécanique des deux vantaux,
puis le sas est franchissable. Consoles CRT encastrées dans les flancs,
câblage de plafond et casiers de données ; ni borne, ni vidéoclub.
Le sas s'ouvre depuis le titre comme essai séparé. Pas d'effet sur les
records ni la progression de l'épisode. À terme le sas pourra devenir
un embranchement court, pas un mini-jeu qui téléporte hors du vaisseau.

### Premier voyage : Sas Prisme → Résonance

Une fois les six cibles cassées, les deux vantaux se déplacent pendant
0,6 s dans le vrai contour de collision du sas. La raquette reste en
retrait pendant l'ouverture. Résonance est déjà construite derrière
la porte et prend le relais sans écran intermédiaire, sans bille
neuve, sans remise à zéro du score. Son diaphragme mobile est
différent de la rangée du premier sas : la règle suivante se découvre
en avançant. Ce trajet de deux salles n'est pas encore le mode sans
fin complet.

### Transport adaptatif, à la manière de Metal

Le moteur sonore natif reprend le principe de Metal et de
[l'iMUSE de LucasArts](https://patents.google.com/patent/US5315057) :
un état d'action demande un nouvel arrangement, mais le transport
musical garde la phase et fait un raccord au lieu de redémarrer.
En pratique : approche, deux cibles, quatre cibles, ouverture du sas,
Résonance, arrivée. La demande la plus récente l'emporte si l'action
change pendant un pont. Les voix accordées du voyage rejoignent la
musique existante à la mesure ; la couche boost change au prochain
temps, sans changer le tempo. Raccord d'une mesure sous forme de
fondu musical ; ce n'est pas une reprise de thèmes LucasArts ni
une copie binaire du moteur de Metal.

### Troisième salle : Pont de maintenance / Essaim

De Résonance, on voit déjà les deux files de drones de maintenance du
pont suivant. Elles coulissent en opposition ; les barres lumineuses
indiquent le sens et le risque sans reprendre des silhouettes
d'extraterrestres. À l'entrée, une capsule de **percée** peut être
captée avec la raquette : pendant sept secondes la bille peut détruire
les drones qu'elle touche au lieu de rebondir. Les capteurs passent
au vert menthe pour rendre l'opportunité visible. Si on la laisse
passer, le goulot central reste franchissable ; aucun bonus ni
déclenchement n'est nécessaire pour ouvrir la sortie. La capsule
n'est plus récupérable loin derrière soi.

L'orchestre conserve l'horloge de Résonance. La formation déclenche
une phrase régulière ; la percée demande une variante inversée sur
un pont de mesure. Le voyage garde les règles de rebond et le
même score entre les trois pièces. Il reste un parcours expérimental
scénarisé, pas encore une génération infinie de salles.

### Pharmacie de bord fictive

Les objets ramassables sont des gélules fendues ou des comprimés biseautés,
portant des couleurs et des gravures propres au vaisseau. Un registre
maintient douze signatures plus un profil générique, sans modifier les
règles ni les délais des bonus. Exemples : la percée coupe la lumière
en vert menthe et colore brièvement le son en radio ; le multi dédouble
les lumières en orbites sans modifier le son ; la brume donne une
réfraction violette plus large et une texture radio.

Les paramètres optiques restent sur le décor et la couche périphérique ;
la projection de la bille, de la raquette et des volumes de collision
n'est pas changée. Le mode confort garde les objets lisibles, sans
distorsion supplémentaire de l'image ni du son. L'effet radio passe
par une enveloppe bornée, sans changement du volume système ni pic
plus fort. Ce sont des accessoires et des effets fictifs, pas des
reproductions ni des noms de produits réels.

## Voyage Prisme : rallumer le vaisseau

Le protagoniste ne tire pas. La bille remet le vaisseau sous tension :
le dernier impact propage une rémanence le long des rails, en espace
monde. Pas de flash ni de déformation ajoutée en confort. Les références
restent des gestes reconnaissables : casser une rangée, lire une formation,
préparer le rebond ou accélérer entre des anneaux. Aucun sprite ou morceau
musical de ces références n'entre dans le vaisseau.

1. **Effacement 6** : arracher six tuiles d'alimentation pour ouvrir le sas.
2. **Résonance** : lire le diaphragme et continuer dans le même couloir.
3. **Essaim** : contourner les files ou ramasser la Percée et détruire un drone.
4. **Observatoire** : reprendre son souffle, puis choisir Azur ou Ambre à
   la raquette. La décision décale une ouverture réelle et fait basculer le
   circuit couleur/musique. Sans balise, le passage neutre reste accessible.
5. **Déphaseur** : lames colorées latérales et seconde porte réglée sur la voie.
6. **Vortex** : traverser six anneaux physiques, ronds puis ovales, en trouvant son rythme de boost.
7. **Horizon** : dernière traversée dans la lumière fixe et arrivée.

Il s'agit d'une suite fermée, dans cet ordre. Les six raccords conservent
la bille, le score, les vies et l'horloge musicale. Infini est un autre
mode, avec son propre générateur et une autre graine à chaque tentative.

### Édition longue

Les sept temps forts relient les 150 sections des trois épisodes dans leur
ordre, plus trois affrontements verrouillés : Sentinelle, Nautile et Cœur
Spectral. Soit 160 sections. Les positions dans l'axe du vaisseau sont mises à
l'échelle sans rétrécir les ouvertures latéralement. Distance totale : 18 km à
5 m/s, soit 60 minutes de vol sans boost ni arrêt. Le temps réel inclut les
rebonds, sas et boss ; ce n'est pas un chronométrage intégral. En cas d'échec,
Rejouer reprend au début du chapitre de la partie en cours.

Bille collée : le moteur laisse la relance active mais plafonne le déplacement
à la position du pas précédent. Une cloison pleine freine la coque ; un choc
rapide interrompt la poussée et marque brièvement la raquette. Le pilote de
démo, le clavier et la manette utilisent ce même pas de simulation.

Les cadres et briques d'effet qui flottaient auparavant ne sont plus dessinés.
Le contact de la bille amorce l'onde 3D à un seul point réel. Le front atteint
ensuite les autres parois, le plafond et le sol. Les capsules peuvent déformer
l'image ou le son, mais ne déclenchent pas cette onde physique, et aucune
déformation ne modifie les collisions.

### Dérive musicale d’Infini

Chacun des six ateliers a une signature originale sur huit notes ou silences :
Quai Néon, Diode, Canal CRT, Salle Relais, Silos Vectoriels et Halo Orbital.
Le motif suit l’atelier généré, pas la couleur choisie ce jour-là ni un tirage
audio indépendant. L’arrangement précédent rejoint le nouveau par un pont d’une
mesure : il n’y a ni relance du transport ni saut de tempo. Le boost apporte
une couche liée à la vitesse réelle et les contacts gardent leurs accents.
Le mode Confort supprime les distorsions visuelles et sonores des capsules,
pas la musique ni ses changements de motif.

Une vraie capsule donne une vision de 5,5 à 9,5 secondes selon son profil :
montée progressive, plateau puis environ deux secondes de dissipation.
La distorsion sonore s'efface avant le dernier reflet. Les accents qui
signalent un chapitre sont brefs et ne déclenchent pas une vision ; ils
n'écrasent pas une capsule déjà active. La durée du bonus de jeu ne change pas.
