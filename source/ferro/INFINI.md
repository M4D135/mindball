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
chaque groupe, avec des portes fixes ou coulissantes et des formations
cassables ; un ravitaillement apparaît à intervalles réguliers. La densité
monte par paliers ; un axe central reste accessible sans bonus ni passage
forcé. Les collisions, le score, la balle et les protections du mode confort
restent ceux du moteur.

Deux secteurs résident en mémoire : le secteur courant et celui qu'on voit
déjà au loin. Franchir la frontière promeut cet aperçu exact dans son
emplacement existant, puis prépare l'autre emplacement. Ainsi l'animation,
la texture et la phase du prochain obstacle ne changent pas en franchissant
la frontière ; le numéro du HUD augmente, sans retour au premier secteur
tous les 50.

Les tests vérifient 520 variantes géométriques, les ouvertures et les cargos
aux phases échantillonnées en portrait et à deux largeurs paysage, 12
raccords rejoués à l'identique avec la même graine et 52 transitions suivies
par le pilote sans toucher aux campagnes existantes.
