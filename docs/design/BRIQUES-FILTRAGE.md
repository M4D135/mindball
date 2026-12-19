# Garde d'occultation — 15 briques fixes inclinées

Ce lot isolé part du garde a53a4fd pour tester exactement une ancienne
trace. Il couvre **15 briques fixes inclinées sur 30**, dans les formes
que la scène dessine vraiment avec Brick. Les briques mobiles, sphères
et bumpers ne sont jamais classés comme des briques fixes. Les autres
volumes et le service historique sont inchangés.

Le modèle est le vrai GLB rendu, soudé à la microunité normalisée :
380 sommets, 756 triangles non dégénérés, 1134 arêtes incidentes chacune
à deux faces, un anneau connecté au lien de chaque sommet. Les 8
triangles dégénérés de l'export ne sont pas des faces d'obstacle.
L'en-tête peut être régénéré puis comparé octet pour octet par la
recette. La boîte ne sert qu'à rejeter les cas lointains : à l'intérieur,
le test utilise trois parités indépendantes et la matière entre les
intersections du segment. Un contact de bord ou un résultat ambigu
ne suffit pas à refuser. La forme n'est ni convexe ni une boîte pleine :
le segment (0,49 ; 0,49 ; 0,13→0,19) passe dans le coin biseauté,
alors que son pendant longitudinal négatif est en matière.

Avec les vraies commandes du Voyage portrait a53a4fd, secteur 41
`l39_o08`, la reprise du tick 106300 reste identique et les états
coïncident jusqu'au tick 106303. Au tick 106304, l'ancien témoin garde
un PaddleCatch dans la matière et une volée supplémentaire ; le lot
refuse le renvoi, produit le vrai manque et laisse le service
historique de cette base. Ce service constitue un défaut distinct
déjà reproduit dans le même maillage. Ne pas livrer ce lot seul comme
correction du service ni comme qualification d'un Voyage complet.
