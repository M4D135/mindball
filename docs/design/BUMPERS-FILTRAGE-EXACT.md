# Candidat : occultation des onze bumpers inclinés

Périmètre du candidat : cinq bumpers fixes, quatre move_x et deux move_y.
Les onze identifiants sont dans le TSV BUMPERS du lot précédent. Le dessin,
les lois de rebond, le gameplay de collision physique et les événements
d'impact ne changent pas : seul le contrôle d'un renvoi de raquette ou
d'un service par rapport à la matière consulte cette géométrie.

Le vrai GLB rendu contient 4 700 facettes. Une soudure à la microunité
montre 40 arêtes à quatre incidences dans le plan z=-0,34. Ne pas traiter
le tout comme une coquille : on sépare les 188, 2 208 et 2 304 facettes
par les arêtes d'incidence deux, puis vérifie la fermeture orientée et
le cycle unique à chaque sommet. Dans chaque coquille, SAT en entiers
sur les triangles non voisins : aucune intersection ; les triangles
voisins sont vérifiés après retrait de 3 ppm de leur contour, limite
explicite de cette preuve numérique. Cela ne démontre pas des surfaces
idéales au micron zéro. Régénération octet pour octet par VolumeBumper.py.

Trois rayons doivent confirmer chaque point intérieur d'une coquille.
On prend l'union des coquilles, jamais la parité globale : (.007,.013,-.273)
est vraiment dans deux coquilles. (.44,.44,-.195) et (.46,.104,.207) sont
libres bien que dans la boîte ; (.38,.15,-.201) est dans la seule troisième.
Le BVH ne sert qu'à rejeter nœuds et triangles hors trajet. Les mêmes clamps
de mouvement sont repris du moteur ; un volume extérieur ou une recherche
indécise ne provoquent aucun refus. Le budget par obstacle et par appel
est de 64 intervalles, 24 points et 4096 nœuds/triangles ; à épuisement,
ne conserver qu'un résultat intérieur déjà prouvé, sinon ancien comportement.
Un service immobile est contrôlé à l'instant de placement seulement.
Le contrôle n'est pas un calcul continu du premier moment d'impact :
un passage très bref peut rester indécis.

Témoins Partie à 120 Hz dans les deux axes : les cinq anciennes poses
sont libres, mais à 0,001041667 s le point XYZ (0,0,803,6250) est réellement
intérieur : zéro Catch, un Miss, zéro faux impact. Frôlement et déphasage aux
mêmes commandes : un Catch, aucune perte et trajectoires exactes aux témoins
sans obstacle. Fixes testés au niveau du balayage exact, non par replay.
CPU Mac Clang et Spark GNU, logs identiques.

Micro-banc Mac : 262 144 points, 120 542 intérieurs, 0 budgets épuisés,
moyenne 0,552 µs par point ; maximum observé de 295 nœuds et 217 triangles
par point, pas une mesure de temps d'image ni de fréquence réelle en jeu.

Branche isolée : aucun Voyage complet, rendu, changement de pilote,
installation, push ni publication.
