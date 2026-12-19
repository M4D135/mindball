# Dérive : mode Infini

**Infini** repart de zéro sur une disposition différente à chaque choix Jouer ou
Rejouer. Chaque processus prend une graine système et utilise un compteur
transformé sans doublons pour les départs suivants. Aucun réseau ni compte
n'est requis. En QA seulement, une graine explicite reproduit exactement le
parcours et le lancement de la bille.

Ce parcours ne relit pas les 150 stages et ne remplace pas le Voyage. Le
générateur compose les secteurs du vaisseau en choisissant positions,
dimensions et cadence des cloisons, nombre et disposition des cargos, ainsi
que la distance de séparation de chaque rencontre. Six ambiances composent
chaque groupe dans un ordre tiré par la graine, sans double au raccord et
sans cycle imposé tous les 18 secteurs. Les portes peuvent coulisser, les
formations sont cassables et des ravitaillements apparaissent à intervalles fixes. La densité
monte par paliers ; un axe central reste accessible sans bonus ni passage
forcé. Les collisions, le score, la balle et les protections du mode confort
restent ceux du moteur.

Au premier sas des secteurs 4, 12, 20… l'ouverture monte et descend à
hauteur constante. Au premier sas des secteurs 8, 16, 24… deux vantaux
se rapprochent et s'écartent ensemble : la largeur ne varie jamais.
Les cycles, courses et dimensions dépendent de la graine. Le rythme est
lent (environ six secondes), et l'axe reste traversable à toute phase.
Le contour, son indicateur de mouvement et les collisions utilisent
la même ouverture calculée. Un contrôle spécifique suit les phases à
120 Hz puis compte les passages de bille dans le vrai moteur sur trois
gabarits, sans boost.

Deux secteurs résident en mémoire : le secteur courant et celui qu'on voit
déjà au loin. Franchir la frontière promeut cet aperçu exact dans son
emplacement existant, puis prépare l'autre emplacement. Ainsi l'animation,
la texture et la phase du prochain obstacle ne changent pas en franchissant
la frontière ; le numéro du HUD augmente, sans retour au premier secteur
tous les 50.

Dans les trois premiers secteurs, le premier sas laisse une fenêtre
autour de l'axe pour rattraper une visée un peu décalée, y compris si le
vantail coulisse. Les autres sas, cargos et paliers sont inchangés.

Les tests couvrent 8 320 variantes géométriques (128 graines) et quatre
formats jusqu'au 2,4:1. Ils échantillonnent l'axe réellement libre par
ouverture et pose cargo, vérifient 15 360 raccords entre groupes sur
1 024 graines et rejouent 12 transitions à l'identique. En plus, un pilote
sans boost franchit 2 048 raccords sur 256 graines en partant de quatre
profondeurs. Les trois premiers sas sont vérifiés sur 4 096 graines,
quatre formats et 32 phases, dont une fenêtre de visée décalée de 80 cm
latéralement et 60 cm verticalement pour une marge de bille de 40 cm.
Ce banc ne mesure ni le niveau des joueurs ni leur taux de réussite. Ils vérifient la
graine changée au lancement normal et à « Rejouer ». Le test natif peut
prendre le chemin de départ du titre puis capturer le premier raccord :

```sh
RICOCHEY_QA_CHOIX_VOL=infini RICOCHEY_QA_RACCORD=oui RICOCHEY_CAPTURES=DOSSIER \
  ./Ricochey.app/Contents/MacOS/Ricochey --essai
```

Compiler avec `RICOCHEY_QA=1` et créer le dossier de captures d'abord. Ce
test natif cale le début juste avant le raccord ; ce n'est pas un vol manuel
complet. Les sections parcourues au pilote sont les vrais pas du moteur,
sans la pose forcée du test de rendu.

## Syncope, les trois ateliers

Certaines graines insèrent un triptyque Balance, Séquenceur, Échappée
après le seizième secteur. Portiques décalés, ouvertures rondes à rythme
régulier, puis losanges de plus en plus larges et espacés : ce sont des
portes et des cargos physiques, sans changement de la simulation. Les
ascenseurs, doubles guillotines et secteurs hors Syncope sont inchangés.

Le contrôle Windows `infini_syncope_geometrie_raccords` et le test partagé
`SyncopeInfini` vérifient 50 graines, quatre formats et quatre vols
continus de 64 raccords sans boost. Les portes et leurs cargos passent
par le maillage commun déjà utilisé par Direct3D, sans shader spécifique.
