# Objets à ramasser : cinq silhouettes

Le catalogue visuel du moteur emploie une gélule bicolore, un comprimé
rond à rainure, une pastille à six côtés et embossage, une fiole à bague
et bouchon, et un cristal à facettes. Les silhouettes, reliefs et joints
restent distincts sans dépendre de la teinte. Pas de marque ni de halo
plus large. Les 13 types conservent leurs couleurs et signatures d'effet.

Seule la présentation change. Pour chaque objet, la plus grande dimension
visible du maillage vaut entre 75 et 85 % de celle du témoin : ce n'est
ni une réduction du rayon de prise, ni un changement de placement,
rareté, bonus, collision ou dynamique de bille.

Le test `ObjetsBonus` borne toutes les dimensions et vérifie l'usage des
cinq modèles. Il rejoue les deux collectes authentiques de l'Observatoire
dans les deux formats : états physiques, scores et événements à l'identique.

## Comparatif QA Metal

Construire avec `RICOCHEY_QA=1`, lancer l'exécutable natif avec
`--essai` et les poses `RICOCHEY_QA_POSE=objets-bonus-paysage` et
`objets-bonus-compact`. Employer un dossier `RICOCHEY_CAPTURES` différent
pour chaque pose et variante. `RICOCHEY_QA_OBJETS_ANCIENS=oui` reprend
strictement les deux formes et dimensions du build 31, avec leurs
matériaux historiques. Chaque pose teste une vraie prise avant de montrer
les cinq modèles à caméra identique. Ce banc ne modifie aucun profil.

Les quatre lancements Mac Apple M5 sont verts : rendu Metal 1100×690
et 440×680, deux variantes à chaque taille, angle/position identiques.
En paysage les cinq volumes sont intégralement visibles ; en portrait
la raquette peut masquer le bas d'un objet comme avant, sans halo ou
passage à travers l'écran. Les reçus ne sont pas un test de lisibilité
sur tous les écrans ni une mesure de fréquence d'image en partie.

## Build 38 : objets plus discrets

L'encombrement affiché sur chacun des trois axes vaut 82 % de celui du
build 37. Toutes les silhouettes sont conservées, y compris Ganja et les
deux variantes du choix rouge/bleu. Les dimensions du système de
ramassage n'utilisent pas ce catalogue. Les parcours existants vérifient
les mêmes centres, collectes, événements, trajectoires et scores.


### Réduction de 28 % après le pilote 43

Le catalogue garde ses cinq maillages et leurs centres. Le coefficient visuel
commun Metal/D3D passe de 0,82 à 0,59, soit 28 % de diamètre de moins.
L'option QA `temoinV43` rend l'ancienne taille avec les mêmes matériaux.
Le banc natif Windows prend les deux images au même pas et vérifie le rapport
0,59/0,82 sur les trois axes de chacun des cinq objets réellement soumis au rendu.
Aucune aire de collecte, physique de bille ou règle d'activation ne change.
