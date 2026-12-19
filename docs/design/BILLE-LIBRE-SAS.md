# Bille libre à bout portant, candidat de qualification

Graine Dérive `0x90b8742cf3ae619d`, 1100×690. Les reproductions utilisent les niveaux
du jeu sans remplacement et un ordre tenu : avance et boost, axe (+.95, 0)
au secteur 1, (−.95, −.75) au secteur 2. Au pas 181/152 le plan normal de
contact de la sphère, face moins rayon moins 0,5 cm, est derrière le prochain
trajet de la coque. La profondeur relative ne pouvant pas être négative,
l'ancien moteur résout un vrai impact mais finit légèrement trop loin. Le
renvoi de raquette du pas suivant est alors déclenché dans un volume où le
centre seul paraît libre et le disque de la sphère est dans la matière. La
bille reprend trop près de la raquette : l'ancien filtre de traversée ne
réexamine pas le sas et sa trajectoire le franchit.

Le candidat laisse la place au contact uniquement si le pas court
rencontre encore la même face opaque au moment réel du contact. Le moteur
enregistre exactement le même type d'impact, une seule fois, à la vitesse
de retour normale. Le renvoi ou le service qui ferait naître la sphère dans
le volume est ensuite suspendu : test du disque maximal qu'elle projette
dans l'épaisseur réelle de la dalle. Ceci vise portes actives et aperçu,
pas les autres formes d'obstacles, ni l'enveloppe visible de la raquette.
Aucune modification de caméra, de bonus, de dimensions de niveau ou de la
loi des renvois admissibles.

`BilleLibreSas` couvre les deux entrées opaques et le geste de reprise
normal sans boost, jusqu'à la vraie sortie. Un raccord contrôlé exerce le
vrai bonus Bigger, une porte mobile n'est pas assimilée à la raquette et
les entrées légales restent identiques aux témoins sans dalle pour les
deux formats. Les suites `RaccordBalle` et `ColleSolide` restent vertes.
Le témoin complet de l'ancien Voyage n'est pas équivalent : les captures
de bille dans la matière sont désormais refusées. Ce lot n'est pas
qualifié pour publication sans reprise complète et preuves natives.
