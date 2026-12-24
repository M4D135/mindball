# Atelier « repères » : ce que le bord dit, et la vitre toujours visible

**Fusionné dans `lot/socle2` le 24 décembre ; planches refaites : `photos/revue-4/planche-trois-moments.png`, `planche-la-boule-passe.png`, `planche-vitre-cinq-places.png`. Temps de la carte graphique mesurés depuis au calme (`trips/ETAT.md`) : pas de surcoût visible.**

23 décembre 2026. Branche `lot/reperes`, au-dessus de `3412142` (`lot/socle2`). Rien n'est poussé. Application : `sortie/reperes/Ricochey Trip.app`. Planches et mesures : `photos/revue-4/reperes/`.

**Personne n'a joué avec, ni vu l'image bouger.** Tout est jugé sur des photos, des films mesurés image par image et des robots.

## 1. Arrêté devant une cloison : le bord de l'ouverture dit pourquoi

| Ce qui manque | Ce que fait le bord |
|---|---|
| la vitre n'est pas en face | comme avant : lumière chaude, halo, il respire à peine |
| la vitre est en face, la boule doit passer d'abord | un fil froid, sans halo large ni respiration, **plus clair du côté où est la boule** : il se tourne vers elle, comme si elle l'éclairait. Un sillon sombre de chaque côté le détache des cristaux et de la dentelle |
| la boule vient de passer, la voie est libre | le fil s'éclaire une fois tout autour (0,12 s), puis s'éteint (0,55 s) |

- Le fil reste allumé tant que la boule est en chemin, même si le joueur repart déjà.
- **Confort** : le fil est égal partout et fixe ; au passage de la boule il s'éteint sans s'éclairer.
- **Écart avec la piste** : au tiers de la force, le fil se perdait dans les cristaux du Prisme. Il est à peu près à la moitié de la lumière du premier repère (calculé, pas mesuré sur l'image).
- **Corrigé en passant** : aux niveaux 3 et 4, le halo du premier repère était coupé en marches d'escalier dans la version livrée (`planche-avant-apres-bord-et-cadre.png`).

| Mesure | Livrée | Maintenant |
|---|---|---|
| Arrêté sans aucun repère, dix parties de trois minutes par pilote, « avancer » gardé | environ 3,6 % (débutant), 2,1 % (habitué) | **0,14 %**, 0,22 s de suite au plus |
| Le même, 800 parties, mêmes tirages | 0,7 à 3,3 %, 5,4 s de suite au pire | 0,1 à 0,2 %, 0,5 s au pire |
| Renvois à moins de 0,3 s, montées gagnées ainsi, boule dans la matière, parties bloquées | 0, 0, 0, 0 | 0, 0, 0, 0 (dix parties et 800 parties) |

- Mêmes parties au renvoi près (349, 439, 421, 435 renvois) : la règle et le jeu ne changent pas.
- Pas d'éclair : films de 45 s à 60 images par seconde, livrée et nouvelle image pour image. Le repère ajoute au plus 2,1 points d'écart de lumière d'une image à la suivante (Enfer, 4,3 % en tout) ; aucune image de plus au-dessus de 10 %. Deux passages montrés ne sont jamais à moins de 2,1 s l'un de l'autre. Le film « libre » contient le Prisme.
- Sur 82 passages montrés, 9 sont suivis d'un nouvel arrêt à la même cloison.

## 2. La vitre

- **Enfer** : le cadre reste devant les arches, la Chose et les fantômes, aussi pendant qu'on franchit une cloison. Il s'efface toujours au sommet.
- **Couloir astral et pénombre** : en franchissant une cloison, les bords de la vitre se tordaient avec la membrane de l'ouverture. Ils restent droits (`planche-cadre-droit-couloir-astral.png`).
- Vu aux cinq places en Prisme 2 et 4, Dub 2 et 4, Enfer 1 à 4 : les quatre côtés sont là. En Prisme, la vraie vitre passe devant ses jumelles (regardé en vraie partie, niveau 3,5).

Même pose, version livrée (`sortie/final`) contre nouvelle, 96 images (`ecarts-meme-pose.txt`) :

- 83 identiques au pixel près, tous les états compris (ouverture, fin, sommet, retour, Confort).
- 8 en Enfer 3,5 et 4 : seul le cadre change ; hors du cadre, 0,0003/255 en moyenne au pire.
- 5 avec le bord chaud allumé : 0,27/255 au pire, au bord de l'ouverture (et contre le cadre dans le couloir astral).
- À part, 8 images pendant le passage d'une cloison dans le couloir astral : 0,16 à 0,77/255, autour du cadre et sur le fil.

Le coin en bas à gauche n'a pas pu être comparé à la version livrée (elle ne sait pas y tenir la vitre) ; il est sur les planches de la nouvelle.

## 3. Contrôles sur la dernière construction

- `tests/Trip.cpp` passe ; `Trip.hpp` n'a pas bougé. Entrées : 34 contrôles sur 34.
- Débutant, dix minutes : libre 98,4 %, Prisme 97,4 %, Dub 98,8 %, Enfer 97,0 %, exactement comme la version livrée.
- **Temps de la carte graphique : non mesuré.** Pendant toutes les séries, `hote_webgpu` ou d'autres rendus Ricochey tournaient ; l'écart entre les deux versions est noyé dans le bruit. L'ajout est court (quelques calculs au bord d'une ouverture et sur le cadre). À mesurer au calme.
- Les films datent d'avant la correction du cadre dans le couloir astral.

## 4. Vu et laissé

1. **Grille noire dans la tranche des ouvertures, Enfer 2 et 4** (`note-grille-tranche-enfer.png`) : la chair y manque par lignes. Déjà là dans la version livrée.
2. **Encoche sombre aux pointes des ouvertures** en losange et en triangle, à tous les niveaux. Déjà là.
3. **Tout en bas, le côté bas de la vitre est à moitié sous le sol** : 9 pixels visibles au lieu de 16. Il se voit.
4. Au retour du sommet, l'ondulation voulue plie encore la vitre qui revient.

## 5. Pour fusionner

- **`Mac.mm`, une ligne** : `imagetrip::cloisons(tamponTrip,sceneJeu,partie.jeuTrip());` (la fonction reçoit tout l'état au lieu de deux nombres).
- `Tampon::feu` garde sa taille. Dans la passe du couloir, `yzw` portent les trois repères ; `Mac.mm` réécrit `zw` avant les passes plein écran. **Garder cet ordre.**
- Hors de la liste de l'atelier : `Partie.cpp` (il dit maintenant pourquoi le joueur est retenu), `moteur/Jeu.metal` (`bordAppel`), `outils/banc-cloisons.cpp`, `outils/env.sh`.

| Réglage | Où |
|---|---|
| Durées : allumage 0,45 s, éclat 0,12 puis 0,55 s | `JeuTrip.hpp` : `kFonduAppel`, `kPassageMonte`, `kPassageTombe` |
| Quand chaque repère s'allume | `JeuTrip.hpp` : `reperer`, `eclatPassage` |
| Couleur, force, côté de la boule | `Trip.metal` : `tripAppel` |
| Cadre devant ce qui rôde ; cadre qui n'ondule pas | `Enfer.metal` : `enferCadre` ; `Astral.metal` : `astralOnde` |

Nouvelle variable d'essai : `TRIP_VITRE=<x>,<y>[,<s>]` tient la vitre à cette place (-1 à 1, y vers le bas) à partir de s secondes.

## 6. Une erreur de ma part

À 19 h 46, une commande de trop a lancé `sortie/final` sans option d'essai : le jeu s'est ouvert en vraie fenêtre, sans doute avec le son, pendant 38 secondes, avant que je l'arrête. Il n'a écrit qu'un fichier de réglages dans mon dossier jetable, effacé depuis. Mes lanceurs refusent maintenant de démarrer sans option d'essai.
