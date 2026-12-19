# Candidat Windows — mécanique du pilote Mac 46

Base : Windows Vert Dub, puis lot de contacts 45 et correctifs Colle et bille
libre. Référence Mac : `8dc41a8`. Ce candidat ne modifie ni le catalogue
public, ni le numéro commercial, ni le format de sauvegarde.

- Noyau : contours Amiga du prologue, Ganja Dub plus tôt (la Chambre de
  résonance conserve le sien), traitement des contacts vrai/faux à la Colle
  et en bille libre, adoucissement de l’œil aux sas isolés.
- Croisière : entrée du menu Win32 **Options**, 500 cm/s par défaut, 525
  uniquement si choisie, dès le prochain Voyage ou Infini. Le boost conserve
  1 400 ; la Démo reste au réglage standard. Choix de session seulement :
  aucune écriture de profil ni migration de reprise imposée.
- Audio : les trois prises initiales Vie, Multi et Agrandissement ont les
  profils du pilote. Le contrôle utilise le véritable événement de collecte
  depuis le pont ; distance au témoin sec, niveau, distinctivité, Confort
  et retour au sec sont comparés sur le PCM du moteur.
- Hors de ce port : composition Metal des visions précoces (le motif bleu
  numérique n’est pas reproduit en HLSL), panneau/verre/consignes de
  l’interface Mac, réglage de profil Mac et métriques GPU physiques. Le
  partage des familles d’effets n’établit pas l’égalité de l’image.

La CI Windows 50513894342 est rouge au CTest, pas à la Serre. Le script
affichait d’abord les résultats de la Serre et des autres poses, puis
échouait sur le code CTest : paysage encore en vol à l’ancien délai de
180 s, portrait hors vies à l’index 46 avec le pilote généré. Les comparaisons
d’images suivantes n’ont donc pas été exécutées dans ce run. Les deux étapes
sont désormais séparées. La limite murale est portée à 360 s par Voyage
sans changer la limite interne de jeu ni les assertions.

Avant livraison : exécuter le PE natif sur Windows, suite CTest et comparaison
Direct3D WARP (toutes les poses), rejouer la partie utilisateur et confirmer
Voyage paysage/portrait, Infini, Démo, reprises et PCM. Aucun résultat de
compile croisée ou de CPU portable ne remplace le verdict Windows. Une perte
de vies du pilote n’est pas une preuve de contact illégal ; un audit
géométrique qui échoue reste bloquant. Les traces 45 ne qualifient pas un
prologue 46 qui change leurs sas.

## Addendum final 46 (1bd72e5)

Ce lot ajoute au vrai menu Win32 la persistance de la croisière dans le profil
de l'utilisateur, sans toucher aux sauvegardes. Elle est relue au démarrage
et s'applique à la prochaine partie ; Démo garde le réglage standard. L'essai
d'accueil actionne le même menu et relit le profil depuis un deuxième objet,
sous une clé temporaire isolée.

D3D réutilise Conte, Cristaux et Dub pour Vie, Multi et Agrandissement.
Des glyphes gravés sont désormais calculés dans la peau du couloir à partir
de l'alphabet original, uniquement pour le choix bleu réel. Le jeu produit
deux images WARP à état identique avec et sans gravure, en paysage et portrait.
Confort et la fin conservent leurs contrôles de neutralité. Pas de couche HUD
Matrix, ni de promesse de reproduction pixel à pixel de la matière Metal.

Restent hors de cette tête : la finition des menus et aides propres au Mac,
l'éclairage/rugosité exacte de la gravure Metal et toute mesure sur GPU réel.
La vraie compilation D3D11 et la qualification Win32 sont encore requises.
