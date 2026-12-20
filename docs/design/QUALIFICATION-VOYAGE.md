# Voyage local · contrôles du 20 décembre 2026

Le candidat Mac 03460bd reste un paquet indépendant, signé ad hoc pour l’essai sur Apple Silicon. Le ZIP local a été extrait et comparé à la copie signée. Le client Metal hors écran a produit 735 images et le même journal que le premier passage. À l’entrée, au milieu et à la sortie du virage, les pixels des trois captures sont identiques. Les écrans de menu et de fin ne sont pas strictement déterministes. Le retour au sas 2 et le passage au sas 3 ont été relus sur disque. Le résultat du sas 3 est identique à celui de la recette Windows.

Le numéro affiché dans le menu, 0.1.9 build 54, est partagé avec la préversion publique. Pour reconnaître le candidat, regarder le nom « Ricochey Voyage local 03460bd » et l’identifiant `fr.estrasse.ricochey.voyage.local`. Le profil d’essai va dans un espace temporaire. Aucun remplacement de l’installation ou du téléchargement.

## Windows

[Référence de jeu a50719e](https://github.com/M4D135/ricochey-pack/actions/runs/50599998900) et [répétition avec les exécutables de test conservés](https://github.com/M4D135/ricochey-pack/actions/runs/50600647419). Le chemin de rendu du jeu ordinaire reste inchangé. Le pas d’un raccord a atteint 234,677 ms sur la seconde VM à la transition des sections 17 et 18. Le jeu s’est poursuivi. Le temps de relecture de texture et le mixage sont mesurés séparément du pas. Cette série ne permet pas de décomposer ce pic a posteriori.

La [recette 68fbc1b](https://github.com/M4D135/ricochey-pack/actions/runs/50601406111) ajoute un exécutable de mesure distinct en activant `RICOCHEY_PARITE_QA` en plus des deux options du candidat Voyage. Les horodatages `TEMPS` séparent la durée de l’appel à `depotV3.sauver` du reste de chaque pas de raccord. Cet appel réalise aussi les contrôles du fichier précédent, la synchronisation de l’écriture et le remplacement. Il ne faut pas attribuer toute sa durée à une seule opération de disque.

Après le retour de la défaite et les quinze minutes simulées, la ligne `FIN_ENDURANCE` donne l’état réel du parcours. Ensuite seulement, la recette réduite de la caisse place l’approche du raté en section 38, sans franchir artificiellement les sections intermédiaires dans la sauvegarde. Les trois captures `caisse-*.bmp` utilisent le même cockpit et la même texture Direct3D que la recette d’endurance. La vérification de reprise relit le point avant et après cette séquence indépendante.

Pour mesurer sur le PC, attendre que le jeu soit fermé. Dans un répertoire temporaire neuf du compte d’essai, utiliser `Ricochey.exe --essai-endurance --journal "<chemin absolu du journal>"` sans option WARP. Exiger une sortie 0, la demande HARDWARE, le périphérique HARDWARE, le modèle Intel Graphics 8086:B090, le champ `refus=0`, une défaite à zéro vie, le retour au sas 2 et la ligne PASS. Utiliser un dossier différent pour le second exécutable instrumenté et vérifier les trois lignes CAISSE. Comparer les empreintes des fichiers de profil et la valeur de croisière avant et après. Arrêter uniquement la recette si une autre partie démarre.

Cette version attend encore un essai sur le PC physique. Les rendus sur texture n’exercent ni la présentation, ni le matériel audio, ni les entrées physiques. Le gel du joueur n’a pas été reproduit avec certitude.

### Résultats de la série 50601406111

Sur Windows Server 2022 avec MSVC, les trois tâches ont réussi. Les 13 tests du candidat, 6 contrôles de la version ordinaire et un essai d’endurance instrumenté sont verts. Les deux passages d’endurance utilisent Microsoft Basic Render Driver 1414:008C via WARP.

- Dans les deux exécutions, défaite au pas 3 558 dans le virage puis retour avec cinq vies, sas 3 au pas 4 434. Les 15 minutes simulées supplémentaires aboutissent à la section 32 après 31 changements de section et 28 reprises, avec 456 rendus sur texture. Aucune conclusion sur les 60 images par seconde à l’écran. La relecture de texture sur la VM atteint 603 ms.
- Pour la caisse, l’approche du raté est placée dans un cas réduit distinct, issu du parcours en portrait. Le rendu affiche « Déplace la raquette pour servir » aux pas 1 et 20. Au pas 21, la bille repart et la consigne disparaît. Sept vies après une seule perte, sauvegarde inchangée. Le contrôle initial exigeait à tort un indicateur de texte complet même quand le message devait avoir disparu. Les deux séries donnent les mêmes captures pour l’attente et le nouveau service.
- Sur la version instrumentée, la sauvegarde V3 occupe 353,06 des 360,64 ms cumulées sur les 31 pas de raccord, soit 97,9 %. La médiane de ces pas est de 11,19 ms. Le maximum atteint 16,51 ms dont 16,24 ms dans le dépôt de la sauvegarde. Le maximum de l’autre exécution, sans chronométrage interne, est de 25,24 ms. Le pic antérieur de 234,68 ms reste inexpliqué. Aucun changement de la politique d’écriture, de la physique ou du moteur de rendu.

Le contrôle matériel reste à faire. Aucune de ces exécutions ne démontre la disparition du gel en jeu sur le PC.
