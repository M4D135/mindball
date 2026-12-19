# Navette extérieure R-01

Le module `NavetteR01.hpp` construit un vrai volume FERRO en coordonnées
locales. Le nez suit +Z ; X va vers la droite, Y vers le bas. Les positions
sont en centimètres, avec l'origine au centre du véhicule. Les bornes
mesurées sont X ±67 cm, Y −54…+19 cm, Z −113…+118 cm. Aucun calcul de
physique ne lit ces dimensions. Un plan de démonstration doit assurer
la marge nécessaire à la coque et à la caméra avant de la montrer près
du bord d'un obstacle.

L'appel `navetter01::maillage<Sommet>()` donne sept lots dans l'ordre de
`Matiere`. Le format de sommet est celui du pipeline FERRO (deux vecteurs
de quatre floats, position et normale). Palette, matière et opacité
sont dans `materiaux`. Six lots se dessinent en opaque avec profondeur ;
le septième (`Verriere`, alpha 0,23) en transparence avec test de profondeur
et sans écriture de profondeur. Ne pas remplacer le pilote par le reflet :
casque, visière, siège, bras et gants sont réellement sous le vitrage.

Le décor total comporte 4 468 triangles non dégénérés, sans texture
ou asset externe. Les raccords de tôles, feux latéraux, entrées d'air
et deux tuyères font partie des silhouettes. Le cockpit conserve le
pilote assis lisible sous trois-quarts avant. Ce lot n'active pas le
modèle dans la Démo et n'adapte pas la caméra.

## Recette hors GPU

```sh
c++ -std=c++20 -O2 -Isource/ferro source/ferro/tests/NavetteR01.cpp -o /tmp/test-navette-r01
/tmp/test-navette-r01 /tmp/navette-r01-maillage.txt
python3 source/ferro/tests/VueNavetteR01.py /tmp/navette-r01-maillage.txt /tmp/navette-r01-planche.png
```

La sortie vérifie les bornes, les normales et l'enveloppe des matériaux.
La planche CPU montre les deux silhouettes et mesure la surface visible
de la tenue et de la visière ; ce n'est pas une capture du jeu. Reste à
qualifier l'intégration Metal, l'occlusion par le tunnel, et la cadence.
