# Mode admin local Ricochey

Le mode admin sert aux tests de stages et à la retouche du brouillon de l’Épisode 1. Il est volontairement inaccessible sur le site public et dans les exécutables natifs Release.

## Accès Web local

1. Exporter puis servir `source/godot/build-web/` sur localhost.
2. Ouvrir `http://localhost:8000/?admin=1`.
3. Fermer la couverture du site avec `Jouer maintenant` si elle est visible.
4. Entrer le code `RICO-ADMIN-81`.

Le paramètre seul ne suffit pas : le runtime vérifie aussi que l’hôte est exactement `localhost`, `127.0.0.1` ou `::1`.

## Accès natif de développement

Dans une build Debug macOS, Windows, Linux ou iOS, appuyer sur `F8`, puis entrer le même code. Une build native Release ne crée pas le panneau.

## Outils disponibles

- Choisir directement un stage de 1 à 50 et le lancer depuis le pack de production.
- Activer ou couper les vies infinies pendant les tests.
- Ouvrir le brouillon de travail de l’Épisode 1 dans l’éditeur.
- Fermer ou rouvrir le panneau avec `F8` tant que la session admin reste active.
- Quitter explicitement le mode admin et restaurer les droits et le checkpoint précédents.

À la première ouverture de l’éditeur admin, `user://ricochey_official_levels.json` est initialisé avec une copie du pack de production si ce brouillon n’existe pas encore. Les modifications de niveaux sont ensuite autosauvegardées dans ce brouillon ; elles ne remplacent pas automatiquement le pack publié.

## Isolation des données

Pendant toute la session admin :

- la progression, les médailles, les meilleurs scores et la télémétrie locale ne sont pas écrits ;
- aucun game over admin ne sollicite la monétisation ;
- les droits jeu complet/éditeur sont accordés uniquement en mémoire puis restaurés ;
- le checkpoint joueur antérieur est remis en place à la sortie.

L’autosauvegarde du brouillon de niveaux reste active par conception.

## Sécurité et retrait final

Le code est une protection pratique contre une ouverture accidentelle, pas un secret de sécurité. La frontière réelle est le double garde-fou `localhost explicite` pour le Web et `Debug uniquement` pour les builds natives. Avant la candidate boutique finale, le panneau et ses preloads pourront être physiquement exclus si l’équipe décide de ne conserver aucun outil admin dans le paquet Release.
