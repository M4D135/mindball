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

## Audit de diversité et d’endurance

`EnduranceInfini` (suite CPU `tester.sh`) contrôle la structure sans aucune
couleur ni matière : ordre longitudinal des portes et cargos, formes,
familles d’animation et axes. La signature géométrique ajoute positions,
dimensions et paramètres des mouvements. Les séquences d’atelier musical
sont comptées à part. Sur les graines 0–49 et 65 secteurs par graine :
3 250 géométries sans doublon, dont 3 035 signatures de structure standard
et 215 salles Syncope signées à part, 670 séquences de quatre ateliers. Ce n’est pas une promesse
d’absence de répétition : le premier sas alterne toujours les deux types
de portes spéciales tous les huit secteurs et les familles restent finies.

Le test standard fait deux vols continus de 64 raccords, sans boost ni pose
forcée, en paysage et portrait. Le binaire de test permet un passage à 256 :
`tests-ferro/test-EnduranceInfini 256`. Chaque raccord doit promouvoir
l’objet préaffiché exact, avancer le tick et conserver le score ; seuls deux
emplacements de secteurs sont résidents. C’est le même pas de simulation
que le jeu, initialisé par la voie QA pour contrôler la graine et joué par
l’autopilote ; ce n’est ni un test manuel d’équilibrage ni un profil GPU.
Le journal donne le temps CPU par pas sur des blocs de 32 secteurs. Sur
Linux, il affiche les pages RSS du processus (pas la taille du tas) ; les
temps et le RSS sont descriptifs, non des seuils de CI.

## Syncope, les trois ateliers

Parfois, à partir du dix-septième secteur, Dérive enchaîne trois ateliers.
La graine peut en omettre complètement dans un bloc de 32, ou choisir
une des positions compatibles ; jamais à la place de l’ascenseur ou de
la double guillotine. Tous les autres secteurs gardent leur génération
antérieure. Une graine reproduit aussi cette bifurcation de grammaire.

1. **Balance** resserre puis ouvre ses portiques rectangulaires en deux
   temps inégaux et fait alterner les convois haut/bas, comme des faders.
2. **Séquenceur** place des ouvertures rondes à intervalles égaux, avec une
   paire de cargos décalée, à la manière des pas d’une boîte à rythmes.
3. **Échappée** espace progressivement ses cadres losange, les élargit
   et disperse les cargos en peigne avant le retour à la Dérive habituelle.

La largeur, le rythme et la profondeur sont ceux de la géométrie
physique ; le nom n'est pas un mode d'action sur la bille. Portes et
cargos gardent les règles habituelles, l’axe central est libre, aucune
vitrine n’est introduite. La structure ne prétend pas suivre exactement
le tempo audio en temps réel : la musique adaptative existante n’est
pas modifiée. Les trois motifs sont reconnaissables quand ils reviennent,
avec variation de cotes, de déphasage et de côté.

`SyncopeInfini` vérifie 50 graines, quatre formats et 48 phases, puis quatre
vols continus de 64 raccords sans boost, de l’ouverture du parcours
jusqu’au retour à la Dérive. `EnduranceInfini` contrôle les géométries exactes
de tous les secteurs mais sépare les répétitions d’ateliers écrits des
répétitions de la grammaire standard. Aucun de ces tests CPU ne qualifie
l’intérêt des tracés pour un joueur ni les performances du rendu.
