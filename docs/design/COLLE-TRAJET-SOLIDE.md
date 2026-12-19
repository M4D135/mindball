# Transfert de la bille collée dans la matière

Sur 45, le verrou longitudinal quand la bille est collée arrête bien la
coque, même boost maintenu. Mais la souris donne une cible absolue et le
moteur y déplaçait la balle à chaque pas, même au travers de matière, et
ne vérifiait que la relance. Au pas suivant, depuis l’autre côté du solide,
une demande légitime dans le vide masquait la traversée qui venait d'avoir
lieu. Le test antérieur demandait seulement de ne pas émettre de Catch
quand la balle avait déjà été mise dans le mur.

Tester maintenant le trajet du **centre tenu** avant mise à jour en
conservant la vraie position précédente si le transfert est opaque. La
raquette reste à la position demandée, boost et caméra ne sont pas
modifiés. Pas de relance implicite après deux secondes si le transfert
reste bloqué. Le premier appui réaligné peut relancer depuis le point
resté libre. Les déclencheurs, vitesses et spin d’un tir valable restent
les mêmes. Aucun changement de physique de bille non collée.

Sas : phases évaluées au vrai temps, contrôle de plusieurs points dans
l’ouverture et subdivision s’il faut changer de trou. Deux trous disjoints
ne forment pas un passage libre. Cargos : corde dans les formes fixes et
recherche temporelle bornée vérifiant le maillage/formes en mouvement.
Tester aussi le terminus afin qu’un budget épuisé à l’entrée ne permette
pas un terminus dont l’intérieur est démontré. On ne rajoute pas de rayon
exigeant face à des relances hors de la dalle : deux remplois témoins
t67375 et t231232 étaient légaux (centre respectivement avant/après).
La correction ne prétend pas résoudre les cas où un décor mobile vient
recouvrir, sans aucune commande du joueur, un centre précédemment fixe.
Pas de correction par dissimulation visuelle.

Témoins du vrai Voyage, relecture du départ puis Colle armée en QA sur
12 poses isolées : sas fixes, mobiles, cargos fixes, mobiles, inclinés,
inclinés mobiles, deux formats. 45 transporte le centre dans la matière,
puis peut relancer après saut de l’autre côté (8/8 cargos). Candidat :
0 centre traversant, 0 échappée, 12 relances licites par recentrage.
Le test permanent ColleSolide, sans Colle QA, vérifie un vrai
ramassage et sa capture, un maintien au boost 260 pas et la relance
finale bit à bit du témoin sans dalle. Les deux traces Voyage complètes
gardent leur journal à l’octet près sur Mac.
