# Balayage des quatre briques inclinées aller-retour

Candidat isolé après 766a40d : l31_o06, l33_o04, l34_o03 et l42_o09.
Restent onze bumpers hors périmètre (voir TSV BUMPERS).

Le contrôle garde les seuils, le budget, le maillage non convexe et la
triple parité existants. La variation de centre est maintenant délimitée
par la même borne de SmoothStep, des pauses et inversions que pour la
sphère A/B, extraite sans changement dans BornesMouvement.hpp. Le contour
extérieur sert uniquement à écarter des intervalles. Aucun refus sans vrai
point intérieur au maillage à son temps.

Témoin contrôlé, volontairement rapide, sur le vrai pas Partie :
les cinq anciennes poses sont libres et le point XYZ (0,0,803,6250) cm à
t=0,001041667 s (1/8 de tick) est vraiment intérieur. Zéro Catch, un Miss,
zéro faux impact. Frôlement et déphasage à mêmes commandes : un Catch,
aucune perte, état strictement identique aux témoins sans obstacle. Biseau
réel permis, même avec déphasage et même si le budget de 24 est atteint ;
matériau voisin trouvé. Essais de cycle, d'inversion, de pause, de clamp
et de trajet nul rejoués pour sphère et brique.

Sorties témoins CPU Mac et Spark identiques. Aucun rendu, Voyage complet,
push, changement de sauvegarde, installation ou activation pilote.
