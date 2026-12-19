# Balayage de sept briques inclinées, sinus vertical

Candidat isolé après d5e6637. Même fonction que pour les briques mobiles
horizontales, avec amplitude Y indépendante de la largeur logique et clamp
sur la hauteur adapté à la scène. Les plans extérieurs ne servent qu'à
rejeter des intervalles. Aucun changement de seuil, de budget ou de
contrat : le seul refus est un point intérieur au maillage non convexe à
son temps. Chemin sans preuve ou épuisement du budget : garde historique.

Sept briques : l28_o04, l29_o03, l43_o09, l44_o08, l46_o06, l48_o04 et
l49_o03. Restent 15 volumes inclinés hors qualification : 4 briques
aller-retour et 11 bumpers (TSV BRIQUESY).

Témoin contrôlé, volontairement rapide, vrai pas à 120 Hz : les cinq
anciens échantillons sont libres, mais à t=0,001041667 s le point
XYZ (0,0,803,6250) cm est intérieur au volume mobile centré en (0,0).
Conséquence dans Partie : zéro Catch, un Miss, zéro faux impact. Frôlement
et déphasage à mêmes commandes : un Catch, aucune perte et trajectoires
identiques aux témoins sans obstacle. Les deux passages dans le biseau
réel (dont déphasé) ne sont pas refusés ; matière voisine confirmée.
Cas amplitude +/- haute : centre Y=250 en paysage, >359 en portrait, en
dépit de la largeur logique 520. Le chemin loin du volume ne coûte qu'un
test d'intervalle et aucun test de parité dans les deux formats : ce n'est
pas une mesure de cadence globale.

Témoins CPU Mac et Spark seulement. Voyage intégral, Metal et distribution
non retestés ; aucune activation du pilote, installation ni publication.
