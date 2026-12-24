# Ricochey Trip : solidité (atelier « solidité », 23 décembre 2026)

**Fusionné dans `lot/socle2` le 24 décembre ; les chiffres ci-dessous sont ceux de l'atelier. Ceux de la version fusionnée sont dans `trips/ETAT.md` et `photos/revue-4/final/` ; l'essai des touches compte maintenant 52 contrôles.**

Branche `lot/solidite`, au-dessus de `3412142`. Rien n'est poussé ni publié. L'image des trips n'a pas bougé : douze poses comparées à l'ancienne version, 0/255 d'écart (`image-inchangee.txt`). `Trip.hpp` n'est pas touché.

Preuves : `trips/photos/revue-4/solidite/`. Tout est fait hors écran ou dans une fenêtre jamais montrée. **Personne n'a encore vu le jeu dans une vraie fenêtre.**

## Ce qui change pour le joueur

1. **Une erreur de la carte graphique ne ferme plus le jeu.** L'image est sautée, tout ce qui était gardé est refait à la suivante. Le jeu ne s'arrête qu'après trois secondes d'erreurs sans une seule image réussie, avec un message à l'écran (avant : il se fermait à la première).
2. **L'image s'adapte pour rester fluide.** Sept marches, de 2,3 à 0,9 million de pixels, 14,5 % au plus entre deux. Perles et panneaux restent à la définition de l'écran. En pleine définition (N), rien ne bouge.
3. **Une fenêtre noire s'ouvre tout de suite** et passe en plein écran pendant que macOS compile les nuanceurs. L'ouverture ne commence qu'une fois le plein écran installé. Après trois secondes de noir, une petite ligne grise : « Premier lancement : les images se préparent… ».
4. **Perdre le premier plan met en pause.** Le jeu d'origine relâche seulement les touches et continue sans joueur. Pas de pause pendant le passage en plein écran.

## 1. Pannes

`Solidite.mm`, `reprendreApresPanne`. Refaits après une image perdue : perles et panneaux, cloisons taillées, versions réduites des textures lues dans les deux dernières secondes (ces commandes-là n'étaient pas surveillées du tout). Les images de travail sont redessinées à chaque image, rien n'est relu d'une image à la suivante. Après trois échecs d'affilée, une file de commandes neuve. Hors écran, l'arrêt reste immédiat, sauf avec `TRIP_PANNE`.

| Essai | Résultat |
|---|---|
| Une image sur deux perdue, et tout ce qui est gardé abîmé exprès (magenta, cloisons vidées), 60 s par trip | parties identiques ; 63 photos prises juste après une panne : 0/255 d'écart (`pannes.txt`) |
| Toutes perdues | arrêt propre 3,0 s après la première, hors écran et sur le vrai chemin du jeu |
| Une sur sept perdue sur le vrai chemin (deux images en route) | la partie continue |

**Seule la panne simulée est prouvée.** Six minutes de jeu pendant que `hote_webgpu` tournait, et jusqu'à six rendus lourds à la fois : aucune vraie erreur n'est venue (`vraies-erreurs.txt`). Je n'en ai pas provoqué : il aurait fallu bloquer la carte des autres équipes. À savoir : l'image perdue est peut-être montrée une fraction de seconde (noire ou ancienne) ; l'alerte finale n'a jamais été vue.

## 2. Image souple

Règle dans `Souplesse.hpp`, sans dépendance, essai dans `tests/Souplesse.cpp`. Elle s'écarte de la règle proposée, parce que les mesures l'ont demandé :

| | Proposé | Fait | Pourquoi |
|---|---|---|---|
| Descendre | 2 retards sur 30 | 4 sur 10 (tout de suite), ou 7 sur 300 (2,3 %) | un autre programme donne de rares retards à toutes les marches : la règle proposée floutait l'image pour rien |
| Vérifier | – | trois marches plus bas, si les retards rares n'ont pas reculé de 40 %, retour en haut et une demi-minute de trêve | idem |
| Remonter | 4 s sans retard | 4 s avec 4 retards au plus | un retard isolé ne doit pas la retenir en bas |
| Remontée ratée | dans les 2 s | dans les 5 s ; l'attente double, une minute au plus | moins d'allers-retours |
| Signal | écart d'affichage, ou carte au-dessus d'une période | écart d'affichage seulement, et seulement si l'image a pris plus de trois quarts de période | la file absorbe les images longues ; une image partie tard ne serait pas sauvée par moins de pixels |

Changer de marche ne coûte rien : les images de travail des sept marches partagent la même mémoire, réservée une fois (un tas Metal par usage). Mesuré sur 88 changements : +0,1 ms sur la première image (médiane) ; une seule remontée sur 29 a donné un retard (`cout-changement-de-marche.txt`). À l'œil, une marche change l'image autant que deux à cinq images de jeu ordinaires (`saut-de-marche.txt`).

**Mac plus lent (`TRIP_FREIN=k`), 60 s de jeu, pilote débutant, images en retard après les cinq premières secondes** (`image-souple.txt`) :

| Mac | Trip | Sans (plafond) | Avec | Marche moyenne | Pixels moyens | Changements en 60 s |
|---|---|---|---|---|---|---|
| 1 × | Prisme | 0,06 % | **0,15 %** | 0,00 | 2,30 M | 0 |
| 1 × | Dub | 0,12 % | **0,09 %** | 0,00 | 2,30 M | 0 |
| 1 × | Enfer | 0,45 % | **0,70 %** | 0,25 | 2,22 M | 5 |
| 1,5 × | Prisme | 8,39 % | **1,12 %** | 2,52 | 1,63 M | 15 |
| 1,5 × | Dub | 9,71 % | **0,91 %** | 0,69 | 2,08 M | 12 |
| 1,5 × | Enfer | 31,80 % | **0,97 %** | 1,96 | 1,71 M | 10 |
| 2 × | Prisme | 43,63 % | **2,39 %** | 4,49 | 1,22 M | 12 |
| 2 × | Dub | 54,96 % | **4,23 %** | 4,95 | 1,13 M | 10 |
| 2 × | Enfer | 55,10 % | **1,15 %** | 5,17 | 1,05 M | 10 |
| 3 × | Prisme | 85,38 % | **45,28 %** | 5,69 | 0,96 M | 8 |
| 3 × | Dub | 93,74 % | **33,06 %** | 5,54 | 0,99 M | 10 |
| 3 × | Enfer | 94,77 % | **37,79 %** | 5,85 | 0,93 M | 8 |

- Cible (moins de 2 %) tenue à 1 × et 1,5 ×. À 2 ×, tenue en Enfer, manquée de peu en Prisme (2,4 %) et en Dub (4,2 %) : l'image est déjà près du plancher, le reste vient de pointes de charge. Une série précédente donnait 1,9 ; 3,7 ; 3,1 %.
- **À 3 ×, le plancher ne suffit pas** : 15 à 16 ms par image (médiane) au lieu de 23 à 26, sans marge. Une part ne baisse pas avec les marches : le processeur, et la dernière passe à la définition de l'écran.
- À la cadence de l'écran (`TRIP_FREIN_ECRAN=1`, `image-souple-cadence-ecran.txt`), macOS ralentit la carte à toutes les marches : 14 à 18 % de retards restent à 2 ×, contre 55 à 67 %. C'est sa marge, pas le poids de l'image.

**Le vrai chemin du jeu**, fenêtre cachée, deux images en route, heure d'affichage calculée (`fenetre-cachee.txt`). C'est la première mesure de ce que verra le joueur :

| Carte graphique | Trip | Sans | Avec | |
|---|---|---|---|---|
| À nous seuls | Prisme ; Dub ; Enfer | 1,0 ; 0,6 ; 0,2 % | 1,6 ; 0,1 ; 1,4 % | l'image reste au plafond, ou une marche dessous ; ces écarts sont du hasard |
| Partagée avec trois rendus lourds | Prisme | 52 % | **12 %** | image au plancher (`fenetre-cachee-carte-partagee.txt`) |
| | Dub | 55 % | **14 %** | |
| | Enfer | 65 % | **16 %** | |

Donc, d'après ce calcul : seul sur le Mac, le joueur aura ses 60 images par seconde 98 à 99 fois sur cent. Si d'autres équipes dessinent en même temps, l'image baisse et cela aide beaucoup, sans tout régler : mieux vaut les arrêter pendant qu'il joue.

**Le plancher est-il trop flou ?** Non, mais il se voit de près (`planche-marches-ecran.png`, `planche-marches-detail-100.png`). À mi-chemin, je ne vois pas de différence en regardant l'écran entier. Au plancher, l'image est douce, jamais pixelisée ; la trame du tissu disparaît en Dub, le fil des pétales et les visages d'Enfer s'adoucissent. Boule, vitre et ouvertures restent nettes. Agrandissement simple gardé : un renfort de netteté gagne 0,1 à 0,6 dB mais marque les escaliers des arêtes (`agrandissement.txt`).

## 3. Premier lancement

Mesuré avec une copie au nom d'une autre application, donc un autre cache : celui du vrai jeu n'a pas été vidé (`premier-lancement.txt`, `premier-lancement-final.txt`).

| | Attente |
|---|---|
| Cache vide | 21 à 43 s selon la charge (60 à 100) |
| Relancée | moins d'une seconde |
| Application déplacée ou reconstruite avec les mêmes nuanceurs | 2 à 4 s |

- **Le cache dépend de l'identifiant, pas de l'endroit** ; seule la lecture des sources (2 s) se refait dans un nouveau dossier. Donc : **après la dernière construction, lancer une fois `--verifier-demarrage` depuis n'importe quel dossier**, et le joueur n'attendra que deux à quatre secondes depuis ses Téléchargements.
- Compiler en parallèle ne gagne rien sur ce Mac chargé ; gardé, parce que cela libère la fenêtre pendant ce temps.
- Avant, la fenêtre n'apparaissait qu'après la compilation : rien à l'écran, l'icône qui saute, puis l'ouverture jouée pendant l'animation de macOS.

## 4. Jamais essayé jusqu'ici

Ajouté à l'essai des touches : 47 contrôles, tous bons (`touches.txt`, photos regardées).

- **Pause en plein envol** : le même instant joué avec et sans pause de trois secondes donne la même partie et la même photo (0/255).
- **Premier plan perdu** : par la méthode que macOS appelle ; pause, touches relâchées, Échap reprend au même pas.
- **La vue change de taille** en pleine partie, cinq formats : l'image suit, format juste à 0,05 % près, boule ronde.
- **N en envol, R pendant l'ouverture** : bons.
- **Dix minutes par trip, normal et Confort** : aucune erreur, et la règle est exacte : la même partie au renvoi près en normal, en Confort et avec l'ancienne version (`parties-10-minutes.txt`).

## Variables d'essai

| Variable | Effet |
|---|---|
| `TRIP_PANNE=<n>` | une image sur n finit comme une erreur de la carte |
| `TRIP_SOUPLE=0` | l'image reste au plafond (à mettre pour comparer des temps à ceux d'`ETAT.md`) |
| `TRIP_MARCHE=<0 à 6>` | marche imposée, aussi avec `--poses` (0 : plafond) |
| `TRIP_CADENCE=60` | hors écran, l'image souple s'active ; sans elle, toujours au plafond |
| `TRIP_FREIN=<k>` | avec `TRIP_CADENCE=60` : Mac k fois plus lent, images enchaînées |
| `TRIP_FREIN_ECRAN=1` | pareil, à la cadence de l'écran |
| `TRIP_ATTENDRE=<fichier>` | la partie attend entre deux images tant que ce fichier existe |
| `TRIP_CACHEE=<s>` | le vrai lancement et le vrai chemin du jeu, fenêtre jamais montrée, sans son ; `TRIP_VUE="1710 1107"`, `TRIP_SCENARIO=prisme`, `TRIP_FICHES=<fichier>` (une ligne par image) |
| `TRIP_PLEINE=1` | vaut maintenant aussi pour `--poses` |
| `TRIP_TEMPS=1` | en plus : une ligne par changement de marche et par panne |

## Vérifier

```bash
export NOM=solidite C=<cette copie>
. $C/source/ferro/essai/trip/outils/env.sh && construire
bash $C/source/ferro/essai/trip/outils/solidite.sh                      # tout, une heure environ
bash $C/source/ferro/essai/trip/outils/solidite.sh "" "regle touches"   # deux minutes
```

Étapes : `regle touches pannes marches souple cachee lancement parties`. `TEMOIN=<ancienne application>` compare aussi les parties à une autre version.

## Ce qui manque

1. **La vraie fenêtre** : plein écran, alerte d'arrêt, texte du premier lancement, reprise après un changement de bureau. Lus et essayés en fenêtre cachée, jamais vus.
2. **Une vraie erreur de la carte graphique.**
3. **L'heure d'affichage réelle** : en fenêtre cachée macOS ne la donne pas, elle est calculée. Si l'écran ne la donnait pas non plus en vraie partie, le jeu prendrait ce même calcul.
4. Un écran externe à 75 images par seconde ou plus n'est pas essayé.
5. Pendant qu'on tire le bord de la fenêtre, 175 Mo d'images sont refaits à chaque taille, comme avant.

## Pour la fusion

- Fichiers partagés avec l'atelier « repères » : aucun, sauf `Mac.mm` (le leur, s'ils y touchent). `Composition.metal`, `Voile.metal` et `ImageTrip.hpp` ne sont finalement pas modifiés.
- Si une passe ajoutée garde une image d'une fois sur l'autre, l'oublier dans `reprendreApresPanne`. Si elle ajoute une image de travail, l'ajouter à `Cibles` (`Solidite.hpp`).
- Un nouveau programme Metal gagne à être inscrit dans `prechauffer` (`NuanceursTrip.hpp`) ; oublié, il est seulement plus lent au premier lancement.
