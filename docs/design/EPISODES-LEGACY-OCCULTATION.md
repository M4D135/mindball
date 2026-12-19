# Épisodes historiques et service réellement bloqué

La suite générale Partie/Parcours, conservée telle quelle, reste rouge sur
le candidat. Elle demande au pilote d'origine d'arriver au bout de trois
Épisodes qui ne sont pas exposés au titre standard (Voyage, Infini, Démo).
C'est un résultat distinct des deux nouveaux replays intégraux Voyage.

Le pilote 42 historique rencontrait trois reprises en matière sous des
commandes précises. Avant l’ajout de la collision de l’aperçu, ServiceBalle
réexécutait le pilote dynamique jusqu’à trois ticks mémorisés (46519,
22632, 36401). Désormais le pilote ne joue plus les mêmes entrées aux
mêmes temps. Par exemple à t46519, secteur 14 et bille en vol à profondeur
relative 781 au lieu du secteur 13, profondeur 0. À t22632, secteur 7 mais
bille en vol à +1400 ; à t36401, secteur 11 au lieu du 10. Les anciens
événements ne sont donc pas des invariants vérifiables à ces index.

Les assertions de ces anciens diagnostics restent intactes, disponibles
avec test-ServiceBalle --legacy-episodes (connu rouge sur le candidat).
La cible doit continuer d’exercer Partie/Parcours séparément. Par défaut,
ServiceBalle teste les fixtures contrôlées du même moteur : vraie matière,
placement et pause de service vérifiables, vrais extras, absence de faux
Catch, remise en jeu exacte et preuve de raccord sans perte ni duplication.
Ce découpage ne déclare pas les Épisodes historiques qualifiés.
