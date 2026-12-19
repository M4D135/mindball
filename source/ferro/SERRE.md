# Serre hydroponique du Voyage

Activer seulement sur la section voulue : `s.Status = "serre-voyage"`.
La scène repousse les parois opaques dans deux niches de 248 cm, mais
la boîte de jeu ne change pas. Les vitrages, structures et plantes
restent derrière les plans latéraux. Les fermetures, l'objectif, la
bille et la raquette sont inchangés. Aucun vol à travers une surface
solide n'est ajouté.

Les arbres et fougères sont deux maillages 3D originaux réutilisés ;
leur silhouette provient des feuilles triangulées, non d'un panneau
alpha. Le matériau ne dépend pas de textures et travaille avec une
lumière stable. Les tailles, teintes et travées alternent avec des
graines fixes. Les fougères et arbres hors du champ utile sont écartés
avec des distances séparées. Toute plante reste à l'extérieur du
gabarit même lorsque la fenêtre change de proportions.

`tests/Serre.cpp` vérifie les bornes, les variantes dimensionnelles
et le plafond des appels de dessin. Le rendu ne remplace ni les
collisions ni la qualification des performances sur Windows.
