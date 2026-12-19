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

Deux secteurs résident en mémoire : le secteur courant et celui qu'on voit
déjà au loin. Franchir la frontière promeut cet aperçu exact dans son
emplacement existant, puis prépare l'autre emplacement. Ainsi l'animation,
la texture et la phase du prochain obstacle ne changent pas en franchissant
la frontière ; le numéro du HUD augmente, sans retour au premier secteur
tous les 50.

Les tests couvrent 8 320 variantes géométriques (128 graines) et trois
formats. Ils échantillonnent l'axe réellement libre par ouverture et pose
cargo, vérifient 15 360 raccords entre groupes sur 1 024 graines, rejouent
12 transitions à l'identique avec la même graine et suivent au pilote
256 transitions depuis quatre profondeurs du parcours. Ils vérifient la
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
