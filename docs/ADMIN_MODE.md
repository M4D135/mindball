# Mode admin local Ricochey

Le mode admin sert aux tests de stages et à la retouche du brouillon de l’Épisode 1. Il est volontairement inaccessible sur le site public et dans les exécutables natifs Release.

## Accès Web local

1. Construire la variante dédiée avec `source/godot/build-web-admin.sh`.
2. Servir `source/godot/build-web-admin/` sur localhost.
3. Ouvrir `http://localhost:8000/?admin=1`.
4. Fermer la couverture du site avec `Jouer maintenant` si elle est visible.
5. Ouvrir `OPTIONS`, choisir `ADMIN`, puis entrer le code `RICO-ADMIN-81`.

Le paramètre seul ne suffit pas : le runtime vérifie aussi que l’hôte est exactement `localhost`, `127.0.0.1` ou `::1` et que l’export porte la feature `admin_tools`. Le build Web public sous `build-web/` ne contient pas les scripts admin.

## Accès natif de développement

En lançant le projet source dans une build Debug macOS, Windows, Linux ou iOS, ouvrir `OPTIONS → ADMIN`, puis entrer le même code. `F8` reste un raccourci direct. Les cinq presets Release excluent physiquement le panneau et son garde d’accès.

## Outils disponibles

- Déverrouiller en mémoire le jeu complet, la carte des 50 stages, les droits boutique, tous les styles et tous les succès disponibles.
- Choisir directement un stage de 1 à 50 et le lancer depuis le pack de production.
- Activer ou couper le **God Mode** (vies infinies) dans tous les modes jouables de la session.
- Ouvrir le brouillon de travail de l’Épisode 1 dans l’éditeur.
- Revenir au menu complet sans quitter la session Admin.
- Fermer ou rouvrir le panneau avec `F8` tant que la session admin reste active.
- Quitter explicitement le mode admin et restaurer les droits et le checkpoint précédents.

À la première ouverture de l’éditeur admin, `user://ricochey_official_levels.json` est initialisé avec une copie du pack de production si ce brouillon n’existe pas encore. Les modifications de niveaux sont ensuite autosauvegardées dans ce brouillon ; elles ne remplacent pas automatiquement le pack publié.

## Isolation des données

Pendant toute la session admin :

- la progression, les médailles, les meilleurs scores et la télémétrie locale ne sont pas écrits ;
- aucun game over admin ne sollicite la monétisation ;
- les droits jeu complet/éditeur sont accordés uniquement en mémoire puis restaurés ;
- le profil complet est dupliqué avant activation puis restauré à l’identique à la sortie ;
- le checkpoint joueur antérieur est remis en place à la sortie.

L’autosauvegarde du brouillon de niveaux reste active par conception.

## Sécurité et séparation des artefacts

Le code est une protection pratique contre une ouverture accidentelle, pas un secret de sécurité. La frontière réelle combine désormais trois couches : export Web Admin séparé, localhost explicite et code hashé. Pour les cibles commerciales, `verify-admin-artifact.sh` inspecte chaque PCK/binaire et fait échouer le build si `admin_panel` ou `admin_access` réapparaît.
