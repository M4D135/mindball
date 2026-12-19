# Œil de réfraction dans Voyage

Quand le joueur choisit et prend la capsule bleue de la section 75,
une paire de courbes et quatre éclats dessinent un œil dans le volume
du prochain passage admissible. Vingt petits traits sans écriture de
profondeur, répartis entre le quart et le dernier tiers du chambranle.
L’ouverture calculée à l’instant du rendu garde ses dimensions : le
motif est retiré s’il ne tient pas à l’intérieur avec sa marge. Un seul
sas à la fois, ni symbole d’interface ni surface réelle à casser.
L’enveloppe dépend de la distance et de la durée de la capsule ;
Confort, la rouge et un simple accent sans ramassage n’affichent rien.

`tests/OeilSas.cpp` rejoue le ramassage publié puis l’ouverture du
premier sas en paysage et portrait. Il contrôle la présence sous la
bleue, l’absence sous la rouge et Confort, et la matière à l’intérieur
du passage. La preuve Metal utilise `RICOCHEY_QA_POSE=oeil-vol` :
départ de test proche du vrai objet (sans le déplacer), collecte
par la vraie entrée de jeu puis autopilote sans retoucher la porte.
`RICOCHEY_QA_OEIL_TEMOIN=oui` coupe exclusivement ce motif pour les
comparaisons. Pas de nouveau matériau, shader, collision ou vision
ailleurs. Les piliers et autres symboles n’entrent pas dans ce lot.
