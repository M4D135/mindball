# Ricochey · entrée et reprise · 20 décembre 2026

Candidats de développement Mac 0a964eb et Windows 69ef69c sur les branches codex/virages-pics-mac et codex/virages-pics-win. [Recette Windows](https://github.com/M4D135/ricochey-pack/actions/runs/50558842672). La suite attend les contrôles de la [fiche manuelle](ESSAI-MANUEL.md).

## Résultats hors écran

Trois paires alternées A1 B1 A2 B2 A3 B3 par système, nouveau processus à chaque fois. A désactive les caches ajoutés, B utilise le candidat par défaut. Même binaire instrumenté, réglages et contrôles identiques. Médianes des trois passages en millisecondes, avec le témoin de vérification.

| Mesure | Metal M5 A | Metal M5 B | WARP A | WARP B |
| --- | ---: | ---: | ---: | ---: |
| Entrée | 85,67 | 29,33 | 78,65 | 29,99 |
| Reprise au départ sûr | 42,00 | 23,83 | 52,27 | 28,22 |
| Création du parcours seul | 11,15 | 0,17 | 13,43 | 0,50 |
| Reconstruction du parcours seul | 9,62 | 0,15 | 12,81 | 0,38 |
| Témoin à la reprise | 20,27 | 11,10 | 25,32 | 13,18 |
| Préparation des maillages de rendu à l’entrée | 11,28 | 0,22 | 13,50 | 0,32 |
| Plus lent des quatre pas sondés par passage | 1,03 | 0,85 | 1,03 | 1,07 |

Metal mesure la première image depuis la commande du titre, en 1 280 × 828. Sur WARP, l’ouverture est hors du compteur d’images. Le total d’entrée additionne donc la construction de la vue à la première image de 640 × 414 avec lecture CPU et copie GDI. La première image WARP seule passe de 14,65 à 15,37 ms. La reprise correspond à l’image 262. Les sondes de simulation encadrent uniquement les deux premiers pas de chaque départ.

Sur 3 030 images par condition, le nombre de durées supérieures à 1/60 s passe de 30 à 40 sur Metal et de 42 à 52 sur WARP. Les deux transitions restent au-dessus du seuil avec le témoin. Ces essais réduisent les pics ciblés sans établir un gain de fluidité global. Aucune mesure de fréquence affichée. Le témoin rejoue le parcours et reconstruit indépendamment les triangles de contrôle. Sa durée est incluse dans les résultats, sans extrapolation vers la partie interactive.

## Coûts déplacés

La reconstruction des 4 188 triangles fixes était répétée dans le jeu, le témoin et le rendu. Le candidat prépare au démarrage les sommets des murs, des quatre sas fixes et du fond pour le seul parcours combiné de demi-dimensions 414 × 260. Chaque défi recrée ses propres triangles à partir de ces sommets constants et conserve ses objets mobiles et ses références propres. L’ascenseur, la bille et l’état des commandes ne sont jamais partagés.

- Sur Mac, la préparation anticipée coûte 11,78 ms de géométrie et 22,33 ms de textures. L’accès aux textures à l’entrée passe de 19,68 à 0,006 ms. Les bibliothèques et pipelines Metal étaient déjà créés avant le menu (8,08 puis 9,06 ms dans la série finale). Le GPU de la première image prend 3,24 puis 3,28 ms. Une passe exploratoire a mesuré 451 ms de création des pipelines au lancement. Ce coût de démarrage varie et reste distinct du vol.
- Sur Windows, la préparation de la géométrie coûte 13,17 ms. La compilation et création des shaders WARP (5,97 ms) et les autres ressources Direct3D (5,57 ms) passent avant le menu. Le périphérique est réutilisé au retour. Son coût reste présent au lancement.
- Une première série Mac a été interrompue pendant la création d’un dictionnaire AppKit contenant une valeur absente. Journal conservé dans essais-mac/apres2.log. Les attributs du texte sont désormais conservés avec repli sur la police système. Les six nouvelles passes et les contrôles audio ont terminé. Ce correctif est commun aux deux conditions finales.

## Contrôles et reproduction

Les douze passages de cadence respectent les 2 018 pas de référence, sans tolérance supplémentaire. Le premier écart interplateforme demeure la hauteur de l’ascenseur au pas 224, maximum 0,000003815 cm. Huit captures de vol Mac identiques octet par octet entre A et B. En essais séparés, les 27 événements PCM conservent types, pas et crêtes sur chaque système, avec silence en pause, au titre et en mode muet. Le chronométrage exclut les attentes du mixeur de test.

Reprendre les commandes de CADENCE-VIRAGES.md et MANETTE-SON-VIRAGES.md. Pour chaque paire, activer RICOCHEY_QA_SANS_CACHE=1 puis supprimer la variable. Ne pas lui affecter 0. Conserver les journaux avant1.log et apres1.log, puis les paires 2 et 3. Lancer python3 docs/design/PicsVirages.py DOSSIER. Les mesures du temps par image utilisent les seuils originaux de CadenceVirages.py. ComparerRaccord.py et VerifierPadSon.py contrôlent les traces.

Ni installation, ni publication, ni connexion SSH au PC. Les essais ne concernent pas le disque USB. La distribution Developer ID et la notarisation restent distinctes.
