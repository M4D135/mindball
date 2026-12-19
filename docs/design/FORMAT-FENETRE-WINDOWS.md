# Gabarit de vol figé (candidat 0.1.8)
Le Win32 choisit les demi-dimensions physiques à la création/reprise d'un vol
et non dans WM_SIZE ni dans dessiner. Le message change le client : surface
DXGI, HUD et coordonnée de souris normalisée utilisent toujours sa taille.
La pause, le bilan et la Démo gardent la géométrie de départ ; le raccourci D
continue uniquement de lancer/arrêter la Démo comme avant sur Windows.
La version de cette branche ne détourne aucune commande clavier.

La scène de joueur en portrait utilise le même plafond de focale que Mac
(version source 0beef83), sans déplacer l'œil ni agrandir le tunnel. Les
passes directement basées sur la caméra partagée, notamment l'optique du
sas et la réfraction, utilisent la focale réellement envoyée au GPU. Le HUD
Win32 est une composition 2D et n'a pas d'étiquette ancrée par une seconde
projection. Les plans extérieurs de la Démo gardent leur propre focale.

La recette CPU compare 6200 pas et contacts par combinaison de taille
initiale et vitesse, et vérifie le cadrage de la bille/raquette aux coins.
La QA native redimensionne réellement la fenêtre pendant le vol et la Pause,
compare 21600 pas de Démo avec une partie témoin non redimensionnée, vérifie
la visée aux quatre coins du nouveau client et un nouveau départ portrait.

## Candidat Windows 0.1.9 (54)
La CI intégrale utilise une branche de staging distincte de la branche qui
a produit 0.1.8. Elle valide l'exécutable livré et ses ressources avant de
construire le ZIP, puis contrôle en plus les captures de S80 et les 21600 pas
du vrai client redimensionné. Les sas et rails restent ceux du jeu 0.1.8 :
aucun autre correctif visuel de sas n'est inclus dans cette version.
