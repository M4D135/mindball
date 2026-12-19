# Cloison du Déphaseur

Dans le vrai Voyage, après les chambres d’introduction et l’Observatoire,
la sortie du Déphaseur (section 107) est une matrice de neuf panneaux de
céramique. La raquette et la bille suivent les règles existantes. Une brique
qui disparaît ouvre son propre volume, sans déplacer ni supprimer le cadre.
Les joints de 2 cm sont plus étroits que la bille ou le gabarit d’avance
utilisé par la caméra. Une brique intacte n’est pas rendue transparente
comme les débris du reste du tunnel. Les pièces ne reprennent ni sprite,
ni forme d’objet d’un jeu commercial.

Deux briques protègent des capsules derrière le mur : le bouclier au centre
et le multibille dans le panneau haut. La réserve est absente de l’image et
du ramassage jusqu’à la destruction du panneau correspondant. La collecte
reste automatique seulement quand le joueur amène physiquement sa raquette
sur la capsule, comme pour les autres bonus. Le fracas et les particules
utilisent les vrais événements de contact, sans déformation de la trajectoire.

Qualification : `tester.sh` (dont `tests/CloisonBriques.cpp`). Les mailles
du cadre sont entièrement bloquées par les briques intactes, même pour le
rayon de 18 cm du gabarit caméra (grille à 4 cm : 15 906 à 16 009 centres,
quatre formats : 1100×690, 440×680, 956×440 et 1600×450). L'espacement
horizontal est fixe, contrairement aux obstacles isolés : il ne s'ouvre
pas artificiellement en écran large. Les tests font ensuite avancer,
renvoyer et physiquement détruire une ou deux briques par la bille dans
les quatre formats. Le secteur est franchi sans perte de vie ; une vraie
collecte est constatée en compact. Un essai place la raquette directement à
portée de la capsule et confirme qu'elle ne se collecte pas avant
déverrouillage. Le Voyage entier et la démo restent des tests séparés.

Pour le témoin Metal, lancer l’exécutable QA avec `RICOCHEY_QA_POSE=briques`
et `RICOCHEY_CAPTURES`. La variante `RICOCHEY_QA_BRIS=oui` reproduit
les rebonds du jeu et élimine deux briques puis recadre l’image au même point,
sans réinitialiser la casse. Cette pose n’existe pas dans le binaire public.

## Alternateur (section 138, après le Vortex)

Le parcours normal contient aussi une voie haute, qui reste ouverte si on
choisit la vitesse, et une voie basse derrière quatre cellules de céramique
cuivrée (les extrémités prennent deux rebonds). Ouvrir les cellules centrales
donne accès au multibille et au score doublé, jamais sans la casse
correspondante. La traverse entre les deux voies reste pleine. Trois
diffuseurs arrondis rythment ensuite la traversée. Cette section prend la
place d'une section longue à durée nominale inchangée et ne touche ni au
Déphaseur ni à Infini.

La recette reprend la vraie sauvegarde du Voyage au départ de la section,
pilote la raquette et valide la destruction et le ramassage aux deux
formats. Elle rejoue en compact la dérivation haute sans toucher aux briques
et vérifie aussi le blocage de la voie basse intacte en très grand angle.
