# Recette « premier vol », Voyage et boss

Ce protocole n'est pas un verdict boutique. Il sépare trois résultats :
une trajectoire existe, elle fonctionne à petite taille, et un vrai joueur
comprend quoi faire. Le banc couvre les deux premiers ; le dernier se juge
sur une partie humaine sans connaître l'intérieur du programme.

## Partie au clavier et à la souris

1. Ouvrir le jeu dans une fenêtre normale, puis le refaire en fenêtre
   verticale compacte, autour de 440 × 680. Au titre, partir en **Voyage**.
2. Dans Effacement, tenir **Q** (ou le clic gauche) pour avancer puis
   relâcher pour mieux traiter le retour de la bille. Couper la première
   série de six cibles en frappant avec la raquette : un décalage sur la
   raquette fait repartir la bille dans la direction opposée. Le sas doit
   rester fermé tant qu'il en reste une. Dès le dernier impact, les deux
   vantaux s'écartent ; tenir Q pour passer.
3. Traverser les 25 sections qui suivent. Ne pas prendre un rebond de bille
   pour un mur bloquant la navette : tant qu'un chemin physique existe, Q
   permet d'avancer à la vitesse normale ; l'ouverture et les obstacles
   conservent leurs collisions. Après un bonus colle, un appui sur la
   barre d'espace ou un clic relance la bille. Le raccord doit conserver
   balle et vies, puis afficher la chambre de résonance.
4. Durant les duels, tenter d'abord d'avancer sans viser. La navette
   s'arrête sur son repère et un mur plein protège la suite. Relancer en
   visant et vérifier que chaque détruit reste visiblement détruit.
   - **Sentinelle** : deux ailes et un noyau mobile à trois impacts.
   - **Nautile** : trois lobes décalés et un noyau mobile à trois impacts.
   - **Cœur spectral** : deux relais et deux noyaux à trois impacts chacun.
5. Pour chaque duel, contrôler la lisibilité des protections en mode
   confort, tenter un turbo face clôture, puis vérifier sur le dernier
   élément détruit la séquence complète : démarrage fermé, ouverture
   progressive, franchissement, aucun retour du mur/objet éclaté.

Questions à noter à froid : était-il clair que le vaisseau attendait les
cibles ? A-t-on trouvé le décalage de raquette sans explication ? En
compact, les actifs restent-ils reconnaissables au loin ? Un module
paraît-il indestructible ? Une des deux orientations demande-t-elle
sensiblement plus d'efforts ? Signaler l'endroit et, si possible, la
captation ; ne pas assimiler succès d'un automate et facilité humaine.

## Épreuve déterministe

Exécuter le test avec le reste des suites :

```bash
bash source/ferro/tester.sh /tmp/recette-ricochey
```

Pas de triche de simulation. Chaque ordre passe par `Partie::pas` : position
souris bornée, avance, relance. Le pilote de duel choisit comment renvoyer en
comparant de vraies copies de ce seul prochain échange ; sa vitesse de
raquette est limitée à 2 600 cm/s. Aucune pose virtuelle, correction de
vie, traversée forcée ou téléport de balle n'est utilisée. Les trois duels
sont chargés depuis leurs géométries réelles dans des manches indépendantes
démarrant à zéro. Le chapitre complet démarre par `demarrerVoyage()` et
ne saute aucune section. Le compact de ce banc est un **format de fenêtre**,
pas un port iOS/Android ni un essai tactile ou un profil de GPU.

Pour obtenir ou relire une trace (x, y, avance, relance) à 120 Hz :

```bash
exe=/tmp/recette-ricochey/tests-ferro/test-PlaytestVoyage
"$exe" 2 compact /tmp/spectral.trace
"$exe" 2 compact /tmp/spectral.trace rejouer
"$exe" -1 paysage /tmp/chapitre.trace
"$exe" -1 paysage /tmp/chapitre.trace rejouer
```

`0/1/2` charge un duel séparé, `-1` joue le premier chapitre, `-3` joue le Voyage entier. La relecture
ne fait plus de recherche des coups : elle consomme uniquement la trace
et exige qu'elle se termine exactement au même résultat.

## Premier résultat, base d1070bd

| Parcours | 1100 × 690 | 440 × 680 |
|---|---:|---:|
| Sentinelle | 11,96 s / 6 renvois | 15,18 s / 8 renvois |
| Nautile | 21,83 s / 11 renvois | 13,28 s / 8 renvois |
| Cœur spectral | 13,28 s / 6 renvois | 15,19 s / 11 renvois |
| Premier chapitre, jusqu'à la section 26 | 8 min 45 / 125 portes | 8 min 49 / 129 portes |

Six duels réussis : tous les modules détruits, verrou maintenu, ouverture
visible puis passage réel. Les deux commencements atteignent Résonance
sans perte. Ce sont des **temps de simulation** avec aide au ciblage, pas
des temps de joueurs.

Le premier tour utilisant directement le pilote de la démo montrait un
palier d'environ deux minutes dans une section : sa commande
« Avancer » restait à 0 pendant une série de rebonds courts. La même
section se visite en ~22 s lorsque Q est tenu, sans changer l’ouverture
ni la collision. Raison de la correction du **scénario**, pas des règles.

## Raccord des boss et Voyage total

L'horloge d'ouverture du premier boss suivait le joueur jusqu'au troisième.
Au Cœur spectral en compact, à 2 modules détruits sur 4 seulement, la navette
pouvait s'avancer à z=3 480 contre le sas et laisser les derniers éléments
derrière elle. Aucun mur n'était percé, mais la bille rebondissait à bout
portant sans que le joueur puisse faire progresser le duel. L'horloge
d'ouverture est désormais remise à zéro **au changement de secteur**.
À chaque boss, le nouveau banc impose le verrou à z≤1 480 avant la dernière
destruction, puis observe l’ouverture et le franchissement.

| Voyage entier après correction | 1100 × 690 | 440 × 680 |
|---|---:|---:|
| Sections et boss | 160 / 3 | 160 / 3 |
| Portes validées | 1 104 | 1 100 |
| Horloge simulée | 60 min 58,88 s | 61 min 09,02 s |
| Vies perdues par le pilote | 0 | 0 |

Ce sont deux départs naturels depuis le titre jusqu'à Horizon, aucun
raccord sauté. Le test calculé en mode non graphique passe en environ
0,8–1,1 s murale par parcours sur le Mac M5 ; il ne rend pas une heure
d'images ni de son. Des jeux avec un public neuf, une manette physique et
des machines Windows restent nécessaires pour la lisibilité et la fluidité.

### Onde d’impact

Le bonus et la musique n’amorcent plus un front sur une position
arbitraire. Le test vérifie les axes réellement percutés, la projection
du point de contact sur la sphère le long de l’axe du rebond (sans le déplacer
artificiellement sur le bord décoratif du tunnel), ainsi que
les points de contact des faces de portes et d’obstacles. En mode Confort,
aucune déformation ne part. Le moteur de collision reste à pas fixe.

Sur Mac, le diagnostic natif RICOCHEY_QA_ONDE_IMPACT=oui, pour le binaire
QA, affiche la source en coordonnées monde lorsque la première onde se
propage. Le diagnostic ne fabrique pas un impact de test.

### Budget de fluidité, candidat écarté

Apple M5, fenêtre physique 2 200 × 1 380, détail maximal et MSAA 4×.
Deux passages alternés par configuration, même trajectoire de 936 pas,
11 impacts, 7 bonus de stress et même score. 450 images présentées à
chaque passage, aucune perdue ni supérieure à 25 ms.

| Surfaces intermédiaires | p95 du coût GPU, passages 1 et 2 |
|---|---:|
| Référence en mémoire privée | 9,174 / 9,181 ms |
| Candidat en tuiles, MSAA et profondeur du reflet | 9,871 / 10,361 ms |

Le candidat modifie au plus deux niveaux sur 255 sur trois poses fixes.
Il consomme davantage de temps GPU malgré des surfaces non conservées
entre passes : on garde le stockage privé et le MSAA 4×. Des essais
séparés sans MSAA n'ont pas non plus montré de gain reproductible.
Une cadence régulière ici ne garantit rien sur un Mac moins puissant
ou sur un GPU Windows physique.

Mesurer la référence sans capture et comparer à même charge (état du
parcours et dimensions inclus) :

```sh
RICOCHEY_QA=1 bash source/ferro/construire.sh /tmp/ricochey-cadence
RICOCHEY_QA_IMAGES=480 RICOCHEY_QA_MESURE=oui RICOCHEY_QA_STRESS_ARCADE=oui \
  caffeinate -ud /tmp/ricochey-cadence/Ricochey.app/Contents/MacOS/Ricochey --essai
```

Ajouter `RICOCHEY_QA_CADENCE_MAX_MS=25` pour transformer le contrôle en
condition de réussite : tous les horodatages de rendu et de présentation
doivent être présents, sans attente perdue sur la file GPU. En test natif
sur M5, 25 ms passe et 1 ms échoue volontairement (code 18). Une valeur
invalide est refusée au démarrage. Ce seuil n'est pas une option de jeu.

### Un départ, puis propagation

Le premier flash n'éclaire que le voisinage immédiat de l'impact. Aucun
sommet ni reflet de crête ne change avant que le rayon de l'onde n'ait
atteint ce point. Le front balaie ensuite les côtés, le plafond et le sol ;
la scène et les collisions ne sont pas modifiées. Les coins restent
attachés et les vibrations musicales ne lancent pas d'onde.

Test de non-régression : pour un impact latéral, la paroi touchée réagit
avant le plafond/sol, et la paroi opposée en dernier. Tout point situé
au-delà du rayon reste au repos, pour toutes les phases mesurées.
Un rebond réel confirme la source au point d'impact dans l'app Metal ;
Confort ne déclenche ni déformation ni étincelles. Deux passages natifs de
210 images chacun sans dépassement de 25 ms sur M5.

### Découpe des ouvertures rectangulaires

L'ouverture rectangulaire a de petits congés, de 6,5 % du côté le plus
court et plafonnés à 26 cm. Chaque quart de cercle a quatre petites
facettes. Ce même contour tourne avec l'ouverture sur les deux faces
maillées et pour les collisions, où l'épaisseur de la bille est retranchée
sur chaque plan. Les formes rondes, triangulaires et losanges ne changent
pas. Un satiné discret au bord d'entrée et une pénombre dans le chant
font lire une seule dalle : aucune poutre, lèvre lumineuse ou pièce
rapportée. Le sas de boss ouvert se retire toujours derrière les parois.

La suite Portes contrôle les deux faces à trois rotations et reconstruit les
1 194 portes des anciens packs. La suite BossVoyage vérifie que les coins du
gabarit complet restent accessibles après l'ouverture. Les deux relectures du
Voyage sur 160 sections restent distinctes des essais humains.

### Habillage musical d’Infini

Vérifier depuis le bouton Infini que la sortie audio joue effectivement
au moins deux identités d'atelier, avec des changements à la mesure :

```sh
RICOCHEY_QA=1 bash source/ferro/construire.sh /tmp/ricochey-musique
RICOCHEY_QA_CHOIX_VOL=infini RICOCHEY_QA_MUSIQUE_INFINI=oui \
  RICOCHEY_QA_MESURE=oui RICOCHEY_QA_IMAGES=2100 \
  caffeinate -ud /tmp/ricochey-musique/Ricochey.app/Contents/MacOS/Ricochey --essai
```

Le passage de référence M5 a joué trois ateliers avec trois ponts et
2 070 présentations sans perte. Ce n'est pas une écoute subjective ni
une mesure de cadence sur une autre machine.

Les signatures d’atelier ne sont pas seules : trois partitions entièrement
distinctes prennent le relais du fond (Bande magnétique, Signal cathodique,
Dernière orbite), avec leurs propres basses, voix et rythmes. Le synthétiseur
prépare les trois au même tempo, le mixeur choisit celle qui entre par un pont
d'une mesure. La recette précédente utilise la graine QA 2 de façon
déterministe ; à 2 500 images, elle a joué trois morceaux et trois ponts.

Les rails et certains éléments de décor dansent sur les graves du tampon
audio effectivement joué. L'enveloppe ignore les aigus et se dissipe dans
le silence. Elle reste hors caméra et hors HUD. En Confort, les mouvements
et variations de lumière associés aux graves sont coupés, pas la musique.

### Ramifications au passage du front

Le décor révèle trois subdivisions de branches sur le matériau des murs,
en coordonnées monde. Le motif reste fixe : seul le front issu d'une
collision le dévoile puis s'estompe. Avant ce front, après sa traînée, et
en mode Confort, cette contribution est nulle. Ni éclat plein écran, ni
déplacement ajouté, ni incidence sur les ouvertures ou la bille. Les
capsules changent la teinte si elles sont actives, pas l'origine du front.

Pour comparer sur le Mac, lancer la QA avec `RICOCHEY_QA_FX=normal`,
`RICOCHEY_QA_ONDE_IMPACT=oui`, `RICOCHEY_CLIP=1` et un répertoire
`RICOCHEY_CAPTURES`. La recette reproduit deux chocs aux mêmes pas. La
première onde est issue de la bille à (183,73 ; −108,08 ; 1650) ; les
prises 0112 et 0128 montrent les ramifications sur le mur latéral. Rejouer
avec `RICOCHEY_QA_FX=confort` doit conserver les vrais impacts sans avant-plan
décoratif ni étincelle.
