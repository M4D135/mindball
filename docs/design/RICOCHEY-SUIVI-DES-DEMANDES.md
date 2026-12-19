# Ricochey : suivi de l'ensemble, pas de la dernière demande seule

Ce registre reprend le cahier consolidé et la relecture des demandes
visibles. Les statuts ne s'écrasent pas à la demande suivante. Une preuve
locale, une compilation CI et un téléchargement public sont trois états
distincts. Aucun lot rouge n'est déclaré fini.

| Demande historique | Preuve actuelle | Restant et ordre de travail |
| --- | --- | --- |
| Murs solides, vraie boule, raquette et remises en jeu | Service différé testé sur deux Voyages recalculés ; replay portrait Mac/Spark identique avec le périmètre audité. Les 18 sphères fixes ont une contre-épreuve réelle. Aucun correctif collision complet en production. | Couvrir les sphères mobiles, briques et bumpers, vérifier les cas non-manifold, refaire les routes avec le nouveau périmètre, régler la Démo et prouver le raccord sans faux service ni changement du rebond légal. |
| Caméra stable et virages dans les quatre directions avec vrai sol | Causes de sauts isolées. Les variantes qui désaxent la raquette sont rejetées. Prototype de virage issu du vrai maillage en QA, adapté à Syncope. | Valider en mouvement avec garde active et vraies coordonnées ; ne pas prendre un tournant en image seule pour une réconciliation physique. |
| Portes propres, sans poutre de retour, coins entiers, mobiles et destructibles | Portes mobiles et Syncope passent les banques de parcours ; briques et ouvertures mesurées dans de vrais cas. | Revue visuelle ciblée de tous les profils de trous, retour des plaintes sur les coins et poutres ; ne pas mélanger décoration, volume et passage réel. |
| Onde locale concentrique, subtile, au vrai impact | Anneaux raffinés sur Mac avec bons centres et découpe préservée des sas testés. | Mesurer frappes obliques et propagation aux surfaces voisines ; port visuel Windows à vérifier sur la même frappe. |
| Voyage complet, Infini, boss, score, vraie Démo | Voyage 160/3; Infini, Syncope et tests d'endurance. Barème ne gonfle plus comme l'oracle ; Démo Mac automatique authentifiée en recette distincte. | Jeu humain, transitions, équilibrage des nouveaux ateliers et Démo Windows 180 s réelles. Ne jamais réhabiliter un mode qui traverse les murs juste pour passer un test. |
| App actuelle, menu, D et titre, sauvegardes et mise à jour | Mac canonique, versions visibles, portrait et retour large essayés. Ancienne image du titre contenait encore deux tableaux : remplacée par une vraie vue sobre du sas dans le candidat 38. | Confirmer l'installation 38 sans fermer le jeu de force. Même illustration et commandes sur Windows ; profils et mise à jour réelle à revalider. |
| Bonus discrets et lisibles, rouge/bleu, Ganja, Confort | Cinq formes, capsules distinctes, Conte/Prisme/Ganja, effets vrais et tests. Candidat 38 : objets 18 % plus petits à l'écran, zone de collecte inchangée. | Comparer les tailles perçues en vitesse et en compact. Parité stricte silhouettes, palette et sons après CI Windows. |
| Univers original, subtil, jamais de posters ou de vitrines ajoutés | Oculus gravé et apparitions dans la structure, visuels de volumes vérifiés. Vieux JPEG démasqué par capture, retiré dans le candidat 38. | Plus de clins d'œil structuraux et de mondes, pas de personnages/assets copiés. Ne réintroduire ni cadre plat ni vitrine rejetée. |
| Qualité photo, cockpit, nature, eau, son interactif et optimisation | Prisme, verres, Salle relais et débit testés dans les périmètres indiqués. Pas de preuve d'une qualité photo générale sur toutes scènes. | Finition visuelle et audio par atelier, benchmarks GPU en vol, contrôler coût et lisibilité. Haute priorité aux défauts réellement visibles, pas au seul ajout de nouveautés. |
| Matériaux/effets réutilisables dans FERRO | Candidat de condensation FERRO documenté. Le Prisme et les autres traitements spécifiques ne sont pas déclarés intégrés à FERRO master. | Distinguer les formes, matières et procédures réutilisables des répliques de scènes ; qualifier et documenter les exports génériques. |
| Windows à parité du Mac | Public : ZIP de test Ganja/volume/Conte. CI : choix rouge/bleu passé. Œil/Oculus, Syncope, Prisme et Salle relais décomposés en lots portables, dont certains encore en CI. | Produit : intégrer formes exactes, relief, rythme, titre discret et manette/D/Confort. Tester le PC réel une fois l'empreinte SSH confirmée ; ne pas appeler WARP « test matériel ». |
| Site : vrai téléchargement, photos à jour, pas de version précédente affichée | Un lien direct Windows et un lien Mac, statut En développement. ZIP public retéléchargé et vérifié. | Utiliser la photo du vrai accueil sans tableaux et le prochain ZIP vérifié lorsqu'ils sont disponibles ; distinguer Mac de développement, Windows de test, démo et build final. Le site et les mises à jour automatiques restent distincts. |
| Qwen sur Spark, plusieurs conversations | Cahier complet envoyé dans des sessions séparées ; tests CPU et relectures indépendantes. Les suggestions non prouvées sont écartées. | Lancer les tâches les plus utiles en parallèle, vérifier leurs résultats, maintenir actifs les autres lots sans répéter la même recette. |

## Demandes ajoutées pendant le pilote 38

- **Subtilité du titre et taille des bonus : livré sur Mac 38.** Remplacement
  du JPEG du Vortex sans tableaux, même scène de jeu. Bonus réduits à
  82 % de la taille 37 sur les trois axes, mêmes prises et trajectoires en
  portrait/paysage. Changements en attente de CI dans la branche Windows.
- **Plus vif : indépendant de la vitesse.** Répondre immédiatement au
  premier contact réel de la paroi sans multiplier les sources ni masquer
  la balle. Banc d'espacement Infini disponible. La retouche Séquenceur
  de lieu n'améliore pas assez la fréquence réelle des actions : pas
  d'activation sans validation en jeu.
- **Légère accélération : navette, pas la loi de rebond.** Essai séparé
  de 500 à 525 cm/s en avance normale (boost inchangé). Les anciennes
  empreintes divergent, une collecte du banc Briques manque et la
  présentation compacte perd des raccords. Candidat rejeté en l'état.
  Essai à 510 séparé ; aucune vitesse modifiée dans le build installé.
- **Belle Démo, façon Bitume :** boost dans les lignes dégagées, vraies
  prises et réactions variées, vrais volumes couverts par la garde.
  Le nouveau pilote CPU atteint 180 s et 12 sections dans les trois
  formats vérifiés ; la recette native du bouton reste à compléter.
- **Navette et pilote visibles :** vraie géométrie modélisée sous la
  verrière, plans extérieurs de passage/plongée réservés à la Démo,
  puis cockpit pendant la descente. Verrière dégagée, instruments bas,
  priorité au sas et à la boule. Rien d'automatique en partie normale.

## Pilote 39 : ce qui a changé et ce qui reste

- **Installé sur Mac :** la nouvelle Démo (vrais boosts et bonus) et
  l'éclat réflexe local du mur au rebond latéral. Bouton de présentation
  essayé à l'horloge réelle, 180,0059 s, 21 600 pas, secteur 13, retour au
  titre, sans profil. Le build normal distinct compile et passe la suite
  et le test Metal de démarrage. Aucun changement de vitesse normale.
- **En parallèle, pas en remplacement :** vraie navette et pilote en
  test Metal, plans de passage et retour dans un cockpit dégagé en
  chantier ; variations périphériques plus fortes après vraie collecte,
  séparées des motifs 3D (piliers, oculus, arborescence et croix stylisées).
  Confort exact, HUD dégagé et aucun symbole sur une affiche.
- **Priorité aux collisions mobiles :** les 18 sphères fixes et 15
  briques fixes sont des prototypes vérifiés isolément. Il reste les
  sphères/briques mobiles et les bumpers. Le prochain banc doit calculer
  la rencontre avec l'obstacle en déplacement et tracer le point du
  vrai choc ; une pose immobile n'est pas le témoin. Requalifier le
  rebond, le service et ensuite le rendu de l'onde.
- **Windows :** formes et choix rouge/bleu validés en WARP, en plus de
  Ganja/volume/Conte. Le PC n'est pas qualifié ; il répond mais la clé SSH
  locale reste à confirmer. Les chantiers commandes, Démo chronométrée,
  Syncope, Salle relais, Prisme, menu sobre et taille des bonus ne sont
  pas annulés par la publication d'un ZIP intermédiaire.

## Pilote Mac 42 : visions renforcées

- **Installé sur le Mac :** Brume creuse des cavités fractales dans la
  géométrie du tunnel ; Colle plie la peau en accordéon oblique.
  Réfraction périphérique plus marquée et deux signatures stéréo, sans
  hausse de niveau. L'image de la boule et du sas reste intacte dans
  les poses comparées ; Confort, avant et fin d'effet sont identiques.
- **Preuves :** 28 poses Metal dans deux formats et deux vrais
  ramassages. p95 GPU 4,31 → 6,63 ms dans la pose Brume la plus chargée
  sur Apple M5, sans image >25 ms dans ce banc court. Petits GPU et
  Windows restent à qualifier. Le candidat installé est le build 42
  depuis c4bf84f et son démarrage Metal/audio est vérifié.
- **Démo du pilote 41 :** 179,993 secondes du clic au retour titre sur
  Mac, 21 600 pas, entrée via AppKit. La preuve du plan extérieur reste
  distincte : il revient au cockpit, mais le vaisseau ne descend pas
  réellement sur ce tronçon.
- **Chocs séparés :** 149/160 volumes inclinés routés dans le candidat
  collision non installé. Onze bumpers restent hors qualification :
  ils demandent l'union des trois coquilles fermées ; une parité globale
  donnerait un faux vide dans le recouvrement. Pas de changement du
  rebond dans le pilote 42.
- **Windows :** le candidat 417a6ac est passé en WARP, 6/6 production
  et 30/30 QA. Sa démo tourne 181,222 s, avec 8 objets effectivement
  ramassés (4 types) et 517 pas de boost. Cela ne qualifie ni le PC
  physique ni la parité complète avec le Mac 42.

## Pilote Mac 43 : capsule verte

- **Vision Dub :** deux nappes 3D tressées et reflets émeraude/or dans
  le tunnel après la capsule verte de Résonance (secteur 27). Rien
  d'ajouté à la conduite, aux collisions ni au tempo.
- **Preuves :** seize vues de test portrait et paysage ; mêmes 479 pas
  de vol, vraie collecte puis raccord, témoin et candidat à coordonnées
  identiques. À 5,4 s, la vision est encore visible. Confort identique
  bit à bit. Deux A/B en pose fixe sur Apple M5 : p95 GPU 2,28–2,32 ms
  contre 2,44–2,47 ms, 0 image au-delà de 25 ms.
- **Lot collisions toujours séparé :** sur 6585886, deux nouveaux
  Voyages complets 160 secteurs/3 boss, traces Mac/Spark identiques.
  Les anciennes commandes enfonçaient réellement un obstacle mobile :
  leur échec est distinct des deux nouveaux passages licites. Les
  Épisodes historiques restent en qualification avant activation.

## Pilote Mac 44 : loots et retour sur la Démo

- **Installé :** objets bonus à 59 % de leurs dimensions du build 37,
  soit environ 28 % de moins qu'en 43. Le score, les trajectoires et les
  zones de prise restent intacts. Seize objets et cinq profils, quatre
  poses Metal A/B et collectes aux deux formats, suite locale verte.
- **Traversée reproduite séparément, non corrigée dans ce build :** la
  bille de la vraie Démo entre dans une dalle de la section suivante
  vers 14 s en paysage (la coque est à z ≈4459, raccord z ≈5444,
  et le centre de la bille déjà dans le sas à z ≈6627). Le rendu
  montre bien la section à venir, mais l'ancienne collision de vol
  ne traitait que la section occupée par la coque. Un autre cas
  portrait dans la section active reste à distinguer du défaut principal.

## Candidat Mac 45 : la boule rencontre le premier sas du couloir suivant

- **Correctif :** collisions résolues aussi dans le vrai secteur à
  venir, avec ses ouvertures mobiles et sa matière affichée. États
  transportés au raccord : casse et score ne repartent pas à zéro
  quand la boule colle ou est relancée. Le son reste ancré au vrai
  contact, sans double impact, même au moment du raccord.
- **Reproduction et preuve :** mêmes commandes et même état jusqu'au
  pas 1676. Au pas 1677, centre à 6585,553 cm pour une face à 6626,053 cm
  et rayon 40 cm. La bille rebondit de +1300 à −1300 cm/s ; la caméra et
  la coque ne bougent pas à cause de cette collision. Le rayon est
  contrôlé sur les trois formats de la Démo : 0 intersection détectée
  sur chacun dans ce banc. Un ancien contact à 111,317 s en portrait
  ne se reproduit pas avec la nouvelle trajectoire ; son cas actif
  n'est pas isolé comme un autre correctif.
- **Modes de jeu :** les deux relectures CPU Voyage depuis le début
  terminent 160 secteurs et trois boss chacune ; journaux identiques
  entre Mac et Spark, 1204 passages chacun et scores sans doublons.
  La Démo native est allée au retour du menu en 180 s sur le candidat
  collision avant l'ajout du son et de la conservation des dégâts.
  Le raccourci de Démo et le menu Mac 44 gardent les loots à 59 %.
- **Limites :** la suite historique d'Épisodes référençait des ticks
  d'une trajectoire antérieure. Le secteur et l'emplacement réel se
  distinguent désormais à ces ticks ; ne pas appeler la suite
  historique verte. Les Épisodes ne sont pas exposés au menu normal.
  Aucun de ces tests ne qualifie le correctif sur un PC Windows.
