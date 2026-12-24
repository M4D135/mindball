# Ricochey FERRO / Metal, premier prototype Mac

Base : branche codex/ricochey-ferro-macos, commit 83d2023191ccb1f272193f7628657abb92f0e40b.
Référence de jeu : Unreal, pas Godot. Le README Unreal distingue Shipping 150
et Development v21. Les captures natives v21 ne sont pas présentes dans ce checkout ;
aucune parité visuelle ou sonore n’est revendiquée.

## Candidat local 0.1.11 (build 56)

Cette version réunit le contrôle de la bille collée, le relief d’impact,
les visions et la musique du Voyage, ainsi que les trois sols d’Infini.
La démo suit une partie d’Infini. Les plans de poursuite et de passage
lui sont réservés. En cockpit, la focale reste fixe au franchissement des sas.

Le ZIP local porte le début du commit. Le catalogue d’essai de mise à jour
emploie le nom attendu `Ricochey-Mac-0.1.11.zip` pour les mêmes octets.
Conserver la préproduction 0.1.10 (build 55) séparément. Une signature
ad hoc ne qualifie ni le premier lancement sous Gatekeeper ni une mise à
jour entre deux applications signées par la même équipe.

La cible directe se construit avec `RICOCHEY_VOYAGE_DIRECT=1`. Elle conserve
l’identifiant du canal direct, la vérification des mises à jour et les profils
normaux. Extraire une copie séparée ne suffit donc pas à isoler une partie.
La commande `Ricochey.app/Contents/MacOS/Ricochey --verifier-demarrage`
rend quatre images du titre sur texture Metal puis quitte avant la création
de la fenêtre. Elle n’ouvre ni le profil ni la sortie audio. Le mode
`--essai` reste réservé au candidat QA séparé.

D bascule le format sur Mac. Dans Voyage, détruire les dernières cibles
indiquées au cockpit pour ouvrir le sas, puis négocier le virage en section 2.
À zéro vie, reprendre au dernier point. Si la caisse empêche le service,
déplacer la raquette. La Démo du titre suit Infini.

## 0.1.9 (build 54) : orientation, capsules et relief Dub

- **Orientation.** La touche **D** passe en portrait centré sur l’écran
  utilisé, puis ramène en paysage. En partie ou en pause, ce changement
  n’altère ni les dimensions du couloir ni les trajectoires.
- **Infini.** Les capsules à récupérer en vol sont plus variées dans la
  Dérive et sa démonstration ; les bonus de vie conservent leur place.
- **Dub.** La lumière rasante fait ressortir le relief des obstacles pendant
  la vision Dub, sans changer leur géométrie ni leurs collisions.

## 0.1.2 : Prisme, le voyage dans le vaisseau

Préversion macOS Apple Silicon (macOS 15 ou ultérieur), diffusée en une seule
archive dans les versions GitHub. Au titre, **SAS PRISME / EFFACEMENT 6** ouvre
trois salles reliées : Effacement 6, Résonance et Essaim. La progression du
voyage est distincte de celle des épisodes existants.

Le paquet impose macOS 15.0 au binaire (Mach-O) et au manifeste, quel que soit le SDK du Mac de compilation. Cela ne remplace pas un essai sur un vrai Mac sous macOS 15.

Le fondu de proximité est purement visuel et conserve les collisions. La
démonstration ne franchit pas les obstacles pleins. Les bonus prennent la forme
de gélules et de comprimés avec 13 signatures visuelles, dont six accompagnées
d'une distorsion radio brève. Le mode confort désactive ces distorsions. La
musique originale change selon l'action sans remettre sa pulsation à zéro.

Contrôles de sortie : compilation normale et lancement Metal sur Mac,
rejeu natif du voyage avec et sans Percée (version QA), tests de collisions,
de sauvegarde, de confort et de transport musical. Signature ad hoc, pas de
notarisation Apple. L'écoute subjective et la comparaison directe à une
version Unreal en mouvement restent à faire ; ce n'est pas une annonce de
parité à 100 %.

## Compiler et jouer
Depuis source/ferro : `./construire.sh /chemin/de/sortie` (Xcode, Python 3, Apple Silicon).
Ouvrir Ricochey.app. Entrée ou Jouer démarre l’épisode 1.
Souris : viser ; clic gauche, Q ou Espace : relancer/avancer ; clic droit ou S :
boost ; Échap : pause ; D : orientation. Les menus permettent de couper le son.

## Vérifier
`./tester.sh` exécute les suites de simulation, de rendu et de logique, ainsi que les tests de profil sur Mac.
Le projet Unreal autonome n’est plus fourni. Voir [la provenance des sources
et des ressources conservées](heritage/README.md). L’ancienne comparaison
au pawn (6 018 950 pas mesurés pour le prototype initial) reste un résultat
historique : ni le Voyage, ni le mode Infini actuel ne dépendent de ce banc.
`Ricochey.app/Contents/MacOS/Ricochey --essai` ouvre une fenêtre Metal, affiche le menu puis
joue avec le pilote automatique ; programmé pour quitter après la séquence de 240 images.
La variable d’environnement RICOCHEY_CAPTURES peut désigner un dossier de captures existant.
Le test vérifie l’ouverture de la sortie audio, pas le timbre ni l’écoute physique.

Reste à faire : remplacer le rendu simplifié par les vrais matériaux, éclairages,
reflets et volumes Unreal, vérifier les réglages et contrôles natifs dans le temps,
puis comparer un passage identique contre le binaire Unreal retenu et mesurer la
fluidité. Signature locale uniquement, sans notarisation.

## 0.1.1 : caméra et parois

La scène transmet la distance parcourue à la caméra Metal. Les murs, rails et
portes vivent dans les coordonnées de leur tranche. Géométrie, phase des textures
et éclairage de la paroi ne changent plus parce que la caméra avance. Le test
Camera compare les poses et le grossissement en perspective. Les matériaux de
couleur et de relief proviennent des images Unreal (512 px pour ce prototype).
Les obstacles et bonus ne sont plus tous des blocs. Les reflets restent une
approximation : ni les captures Development v21 ni le binaire Unreal n’ont été
rejoués dans cet essai. Les 55 tests de simulation/jeu/son et le test caméra passent.

## Historique des essais entre 0.1.1 et 0.1.2

- Le projet Unreal importe BaseColor en sRGB (réglage final de son importeur),
  N et ORME en linéaire. Les canaux du masque sont R occlusion, G rugosité,
  B métal, A émission. Le convertisseur protège le RGB lorsque A vaut zéro.
- Les GLB produits en même temps que les FBX Unreal fournissent les sommets et
  normales de la bille, du cylindre, du cône, de la pyramide, de la brique et
  de quatre bonus. Les aimants, les portes et d’autres éléments restent à corriger.
- Le chrome rayonne vers le tunnel texturé ; l’approximation ne reflète pas
  encore les portes et objets, ni l’intégralité de l’éclairage Unreal.
- Les deux poses figées reproduisent les paramètres QA du contrôleur Unreal :
  plan du départ 956×440 (distance 0, bille 1250, score 1000, 139 s) et gros plan
  1376×774 (distance 1250, bille 100, score 8888, 42 s). Stage 5 retenu car le
  README Unreal référence explicitement les captures Development v21 stage 5.
  Le binaire Unreal exécuté et les deux captures ne sont pas encore disponibles.
  Pas de verdict pixel à pixel ni de correspondance audio.
- Pour régénérer les comparatifs, construire avec RICOCHEY_QA=1. Dans l’app
  de développement, lancer --essai avec RICOCHEY_QA_STAGE=5, RICOCHEY_QA_POSE
  à depart ou chrome et RICOCHEY_CAPTURES pointant vers un dossier existant.
  La scène est figée, sans faire varier l’état du jeu pendant la capture.
  Dans Unreal Development, les prises homologues sont 06_gameplay_advance et
  08_ball_art_closeup (options RicocheyCaptureSet, RicocheyCaptureStage=5).
  Conserver également un trajet en mouvement : une image fixe ne valide pas
  la fluidité ni le champ de vision dynamique.

### Nouveau lot local : géométrie, lumière, commandes (toujours sans publication)

- Le cœur de `RicocheyGateGeometry.cpp` est compilé tel qu’extrait dans FERRO ;
  seuls les composants Unreal et les conversions de types sont adaptés. Le
  shader ne dessine plus un trou artificiel dans un cube : les deux faces et les
  parois internes ont leurs triangles, normales et UV. Test couvrant les 1 194
  portes des 150 stages, à largeur fixe et à t=0, plus des ouvertures figurées.
- Les 12 maillages source incluent désormais les deux pièces de l’aimant et le
  bumper. Le ciel HDR original 1024×512 garde des valeurs >1 ; le shader
  l’emploie pour le métal et l’associe au tunnel dans la bille. Rendu HDR et
  halo séparés, HUD composé après. Répétition des parois et six colonnes au sol
  calculées selon les valeurs sources. Ce n’est pas encore Lumen/ACES : la
  visibilité de toutes les surfaces réfléchies, l’énergie et la courbe de
  lumière devront être comparées à Unreal.
- Branche de jeu locale : zone morte et lissage de manette repris du code
  Unreal, et correspondance des axes et boutons de gameplay. Les tests purs
  passent ; aucun modèle de manette physique ni parcours complet au menu
  n’est certifié. On ne recherche pas ou n’appaire pas de périphérique.
- Les deux vues QA du stage 5 et l’essai automatisé Metal ont été reproduits.
  Ni le PC ni Unreal sur le Mac ne sont disponibles comme témoin. Ne pas
  déclarer la parité : restent les transitions en mouvement, l’image et le son,
  en particulier les effets d’impacts, le rendu et l’entrée physique.
- Ces mesures ont été réalisées en local avant la publication de la 0.1.2.

### Progression et réglages locaux

La progression reprend le code de RicocheyProgress Unreal et son format v1.
La version Mac l’enregistre avec ses options dans un profil distinct et atomique ;
elle ne lit et ne modifie pas la sauvegarde Unreal. Un profil illisible reste
intact. Les essais automatiques ne créditent ni score ni déverrouillage au joueur.
Jouer reprend au premier stage non terminé ; Rejouer après une défaite régénère
le stage courant, après victoire repart au début. Les restrictions du menu
passent par le catalogue source : l’édition publique garde les épisodes
verrouillés comme Unreal, l’édition QA n’a pas cette restriction.

Test sourcé : une sauvegarde d’essai avec six stages et un record de 4200 est
écrite dans un dossier temporaire. L’app change les effets à 44 % et la
sensibilité à 170 %, lance Jouer au stage 7, quitte, puis un nouveau processus
confirme le même stage, score et réglages. Le profil réel n’est pas utilisé.

### Démonstration d’accueil

Comme le contrôleur Unreal : démarre après 5 s sans entrée sur le titre,
enchaîne les stages 1, 5, 10, 15 et 20 sur les démos successives, et rend la
main après 45 s ou en fin de tentative. Souris, clavier et manette retirent la
démo ; le premier geste ne lance pas une partie ni ne clique un bouton masqué.
La musique de l’accueil reste dans la même ambiance pendant la démo.
Aucun record ou réglage ne s’écrit sur ce parcours.

Le test pur vérifie l’ordre, les seuils et le réarmement. Le test natif utilise
`RICOCHEY_QA_ACTION=demo` avec un profil fictif : le pilote a avancé de 174,6
unités, Entrée et sa répétition ont rendu le titre sans jouer, et les octets
de la sauvegarde sont inchangés. Les entrées physiques de manette n’ont pas
été essayées. Pas de commit, paquet ni publication.

### Impacts, transitions et fissures

Les contacts du tunnel transmettent leur position de collision à une couche de
présentation distincte. La lumière locale décroît en .28 s et le réservoir
d’étincelles ne dépasse pas 96. Le mode confort ne produit aucun éclat et
atténue le flash : ni le mouvement ni la focale de la caméra ne sont modifiés.
Les passages de niveau ont un flash court et réservent le voile de victoire à
la fin d’épisode. Les fissures à perte de vie sont courtes, en relief, et
disparaissent au regain de vies ; pas de panneau ni d’explosion de verre.

Essais natifs : même parcours, 240 images et 456 pas dans les deux modes ;
2 contacts et 2 lumières chacun, jusqu’à 16 éclats en normal contre 0 en
confort. Le timeout QA au niveau 3 passe à 4 vies et montre 1 fissure.
Contrôle de la simulation : 6 018 950 pas, sans divergence avec le calcul
de référence du pawn Unreal. Aucun de ces tests ne mesure la parité visuelle
contre un jeu Unreal lancé. Les captures et les journaux restent locaux.

### Finition graphique : référence de qualité Bitume

Le tunnel et la bille sont maintenant redessinés dans un reflet planaire du
sol. Comme dans Bitume, la passe du miroir est réduite et réutilise les mêmes
objets et le même éclairage que la vue principale. Elle ne dessine que la
moitié basse et filtre la réflexion selon la rugosité du sol. Joints du
damier adoucis, ombres de contact locales, arêtes lumineuses par tranche et
trois sources de la bille issues des réglages Unreal. MSAA 4× sur la vue HDR
principale, résolu avant le halo ; le HUD reste hors du traitement.

Essai court : sur M5, 2 200 × 1 380 ; deux passages avec reflets et MSAA 4×
mesurent 210 présentations chacun, aucun intervalle supérieur à 25 ms, p95
GPU de 9,63 et 10,45 ms. Les deux témoins MSAA 1× n’autorisent pas un chiffre
de surcoût : un journal montre des présentations sans horodatage et l’autre
un GPU plus lent. Ces essais ne prouvent ni 4K ni fluidité sur petit matériel.
Les captures QA avec et sans reflet emploient le même niveau, le même point de
vue et la même position de bille. Pour la preuve, pas de HUD dans cette paire.
Pas de nouveau paquet public.

Prolongement : deux passages pilotés de 20 s, aux niveaux 1 et 5, tous deux
avec reflet, ombres, relief du sol et MSAA 4× à 2 200 × 1 380. Sur la portion
mesurée, 1 170 présentations sur 1 170 dans chaque passage. Plus long intervalle
16,670 ms et 16,667 ms. GPU p95 10,633 ms et 8,549 ms. Le test n’est pas un
essai 4K, une course manuelle ou une comparaison directe à Bitume.
La paire niveau 5 avec/sans reflet laisse le quart supérieur identique au
seuil de 3 valeurs et modifie 79 590 pixels dans le quart inférieur, au sol.

### Parois, lumière locale et raccord de niveaux

Les normales des parois suivent les axes de leurs UV : la normale
longitudinale n'est plus appliquée selon le mauvais axe au plafond.
Le facteur d'échelle des UV et la rugosité .68 des parois reprennent
les paramètres du mode Ultra Unreal. Les sources latérales suivent
la couleur du tronçon rendu, y compris dans la bille et le miroir au
sol. Le relief des matériaux reçoit des lueurs de bord, de la raquette,
et des ombres au contact des portes pleines. Les ombres ignorent les
portes dont une ouverture mord le bord du tunnel. Ce sont des
approximations analytiques, pas Lumen. Pas de modification des
collisions, de la raquette ou de la simulation.

Le test `Camera` compare les quatre surfaces de la même tranche de
part et d'autre du changement de repère : texture, teinte, néon et
dimensions locales doivent rester identiques. En exécution native,
`RICOCHEY_QA_RACCORD=oui RICOCHEY_QA_STAGE=1 RICOCHEY_QA_IMAGES=240`
démarre 150 unités avant la fin du niveau et laisse la simulation
passer réellement au suivant. Pour les captures, ajouter
`RICOCHEY_CAPTURES=/dossier/existant`. Pour chronométrer, enlever
`RICOCHEY_CAPTURES` et activer `RICOCHEY_QA_MESURE=oui` : l'écriture
synchrone des PNG introduit des pauses et n'est pas une mesure du jeu.
Les comparatifs avant/après sont deux versions FERRO et ne remplacent
pas une capture Unreal à caméra et réglages identiques.

Mesures de ce lot sur M5 : en 2 200 × 1 380, MSAA 4×, 1 170/1 170
présentations dans chacun des deux passages de 20 s (niveaux 5 et 1).
Le p95 GPU est de 5,435 et 5,813 ms ; max image 16,667 ms. Les deux
passages de niveau sans capture (1→2 et 4→5) donnent chacun 210/210,
max image 16,667 ms. Le même essai avec capture atteint 116,667 ms
et ne sert qu'à la comparaison d'image.
Résultats locaux : sous Ricochey-FERRO-0.1.2-essai, application QA
dans Lumiere/, mesures séparées du lot précédent et comparatif PNG.
Pas de publication. Prochaine cible visuelle : le volume et la
lumière des portes, à géométrie de collision constante.

### Portes : matériau du chambranle et profondeur

Le portage conserve les faces et les ouvertures découpées par le maillage
Unreal. Les sommets des portes transportent maintenant les tangentes de
cette tessellation (48 octets, contre 32 pour les autres maillages). Les
normales de texture suivent ainsi l'intérieur des ouvertures et leur
rotation au lieu de se projeter comme celles d'un mur du tunnel. Le
matériau reprend l'atténuation .68 → .98 du pawn Unreal ; le chambranle
garde une lèvre discrètement réfléchissante et une pénombre graduelle
vers l'intérieur. Pas de contour lumineux supplémentaire, pas de
silhouette déplacée, pas de modification de la physique.

Test géométrique : 1 194 portes issues des 150 niveaux, tangentes normales
orthogonales, ouverture des rectangles et des contours tournés, et
épaisseurs 650/700 conservées. Pour un plan fixe natif :
`RICOCHEY_QA_POSE=porte RICOCHEY_QA_STAGE=5 RICOCHEY_QA_PORTE=1`
avec `RICOCHEY_QA_TABLEAU=non` et un répertoire de captures. Les poses
utilisent le même moteur FERRO avant/après et ne sont pas des captures
de référence Unreal.

Sur M5 (2 200 × 1 380, MSAA 4×), niveaux 5 et 1 : 1 170/1 170
présentations par passage de 20 s ; maximum 16,668 ms et 16,669 ms.
Raccord 4→5 : 210/210 présentations, maximum 16,668 ms. Suite de tests
complète verte. Binaire QA, captures et journaux dans Portes/ et
Captures/Portes/ du dossier d'essai. Rien n'est poussé ni déployé.

### Fondu de proximité des obstacles

Les portes et les obstacles deviennent translucides quand la raquette
approche de leur volume. Transition spatiale lisse dans les deux sens :
opaque au-delà de 410 cm, jusqu'à 48 % d'opacité à 95 cm ou moins,
y compris pendant la traversée. Ni coordonnées, ni ouverture, ni
collisions ne changent. Les objets en retrait restent opaques.
Le rendu Metal trie les obstacles translucides de loin à près, compose
les faces arrière puis avant sans bloquer ce qui est derrière, et
applique le même fondu au reflet planaire et aux ombres de contact.
La raquette, la bille et le HUD ne sont pas concernés.

Contrôle natif à caméra fixe : `RICOCHEY_QA_POSE=porte RICOCHEY_QA_STAGE=5`,
`RICOCHEY_QA_DELTA_PORTE=-40` juste devant, `110` pendant la traversée.
`RICOCHEY_QA_FONDU=non` permet de produire un témoin QA (pas un réglage du jeu).
À −520 cm, les captures avec/sans effet sont identiques. Le test Camera
vérifie la progressivité et la conservation du placement et des ouvertures.

Mac M5, 2 200 × 1 380 et MSAA 4× : 1 170 présentations par passage,
p95 image 16,667 ms. Niveau 5 avec/sans fondu : 1 contre 2 intervalles
au-delà de 25 ms et GPU p95 12,251 / 10,604 ms ; niveau 1 avec fondu :
4 intervalles au-delà de 25 ms. Maximum ≈33,33 ms. Une seule passe par
configuration : pas de conclusion causale sur les accrocs. Le témoin
et le candidat du niveau 5 gardent les mêmes contacts, pas et effets.
Suites locales vertes. App QA, comparatif et journaux dans le dossier
d'essai. Rien de publié.

### Fondu resserré et cadence

Le joueur a demandé un déclenchement tardif. L'obstacle reste désormais
à 100 % dès 150 cm, à l'avant comme à l'arrière, au lieu de 410 cm.
On n'atteint l'opacité minimale de 48 % qu'à 20 cm ou à l'intérieur.
Le reste du fondu est interpolé ; le modèle de collision n'est pas touché.

Le rendu natif peut préparer l'image suivante sans attendre la fin de la
précédente. Deux commandes Metal au maximum et trois textures HUD
tournantes évitent qu'une texture soit modifiée pendant son affichage.
Les captures PNG attendent toujours le GPU. Le témoin QA
`RICOCHEY_QA_GPU_SYNC=oui` rétablit l'attente pour les mesures en alternance.
Le binaire standard n'a pas accès aux manipulations QA de niveau.

Le fond du tunnel conserve une brume légère et colorée, au lieu de
garder la même intensité de lumière sur toutes les distances. Les bords
lumineux s'atténuent moins vite que les matériaux pour que l'issue reste
lisible. La densité dépend du thème et du temps restant du bonus brume.
`RICOCHEY_QA_PROFONDEUR=non` donne le témoin FERRO à caméra identique.

Sur les huit essais du fondu long (2 200 × 1 380, 450 images mesurées par
passage), intervalles >25 ms dans les deux modes : 4 avec le fondu,
3 sans. Dans l'A/B isolant ensuite l'attente Metal, même fondu et même
rendu, 0 / 1 800 sans attente contre 3 / 1 800 avec attente. Aucun
rendez-vous à file pleine. C'est un résultat court sur ce M5, pas une
garantie sur un autre poste ni un résultat extrapolé à du 4K.

Correction après retour : le fondu applique l'opacité **une seule fois**
sur la surface la plus proche de chaque obstacle. La passe de
profondeur ne dépose aucune couleur ; le passage mélangé ne peut
colorier que les points de profondeur exactement égale. Ainsi la face
arrière ne se superpose plus à la face avant. La même règle vaut dans le
reflet du sol. La portée reste 150 cm, minimum 48 %, sans effet physique.

Le seuil d'entrée se mesure depuis la raquette, et la sortie du fondu
depuis l'œil réel (raquette moins la focale). Il n'y a plus de reprise
d'opacité pendant les 41 images où la raquette avait dépassé la porte
mais où la caméra la voyait encore. Vérifié en conduite automatique
aux niveaux 1 et 5 avec `RICOCHEY_QA_SUIVI_FONDU=oui` : 147 et
149 images suivies, une seule plage de fondu continue dans chaque
passage (95 et 97 images). Rejouer le contrôle avec
`python3 tests/verifier-fondu-traversee.py JOURNAL...`. À 2 200 × 1 380,
les deux fenêtres de cadence donnent 690 / 690 présentations horodatées,
aucun intervalle >25 ms. Pas une comparaison à Unreal lancé.

### Tempo des portes mobiles

Premier prototype d'aide visuelle : le mouvement de l'ouverture est
dérivé de `EffectiveOpening` à 1/30 s d'écart. Aucun mouvement ni
prédiction de collision ne sont modifiés. Sur une ouverture unique,
le bord intérieur et la matière juste autour de la découpe réagissent :
côté actif en translation, reflet plus chaud à la fermeture. Rien de
dessiné dans l'ouverture, pas de contour ajouté aux portes fixes, et
pas de signal lointain. L'intensité est réduite en mode confort.
Les dalles mêlant plusieurs ouvertures restent inchangées pour ne pas
suggérer que l'ouverture fixe se déplace.

Tester par exemple le niveau 6 du premier épisode, porte 2 (taille), et le niveau 12, porte 2
(coulissement). `RICOCHEY_QA_TEMPO=non` supprime le repère pour le témoin
et `RICOCHEY_QA_SUIVI_TEMPO=oui` enregistre les dimensions et le repère
image par image. Les poses comparées peuvent choisir une phase avec
`RICOCHEY_QA_TEMPS_PORTE`.

Pistes proposées, pas promises ni activées : aide sonore synchronisée
aux portes ; replay des trois secondes après un raté ; reprise d'une
porte à mêmes conditions ; fantôme limité au meilleur geste ; défi
quotidien à graine fixe ; atelier court avec contrôle de franchissement ;
enchaînements construits pour le mode sans fin. Priorité après le repère :
valider la lisibilité en conduite puis isoler un replay de trois secondes
sans effet sur le score ni sur la physique.

Validation native : au niveau 6, 768 états successifs du contour sont
identiques avec et sans repère. Au niveau 12, sens gauche/droite
validé sur 468 images ; le coulissement théorique bloqué par le cadre
du niveau 6 ne produit aucun faux signal sur 708 images. Comparer avec
`python3 tests/verifier-tempo.py DOSSIER_DES_JOURNAUX`. Portes fixes
identiques au pixel. Deux passages à 2 200 × 1 380 (MSAA 4×) :
870 / 870 présentations avec et sans repère, 0 intervalle >25 ms.
Il reste à juger son apport en jeu manuel.

### Arcade Prisme, écran quantique et démo

Voir [la feuille de route et les références](../../docs/design/ARCADE-PRISME.md).
Les matières de la coque varient en profondeur pendant le boost et
sur des bonus existants. Les rubans des bonus sont de petits volumes
3D autour du tunnel. Les particules et la dispersion d'écran passent
après le rendu principal, avant le HUD ; pas de déformation de
géométrie de jeu. Le test de capture avec/sans surcouche dénombre
268 130 pixels modifiés de plus de 2/255 hors du centre et zéro au
centre. Le mode confort produit des captures identiques avec le
commutateur d'écran activé ou coupé. Pas d'audit photosensibilité.

Deux séries de stress Mac M5 à 2 200 × 1 380/4× : Prisme 3D en
alternance (450 présentations par passage, aucune >25 ms), puis
surcouche d'écran activée/désactivée (690 / 690 par passage, aucune
>25 ms). Les mêmes déplacements, scores et vies dans chaque A/B.
Le second essai utilise huit déclenchements QA de bonus en plus du
boost forcé ; ce n'est pas un test manuel du parcours.

Démo : la simulation historique laisse la **balle collée** ignorer
temporairement les murs et la **caméra** avancer même devant du solide.
Le pilote de démonstration relance désormais la bille collée par
l'entrée normale. Il revient au titre avant que l'œil puisse traverser
une porte qui ne s'ouvre pas dans son axe ou un obstacle qui le bouche.
Il garde les passages ouverts. Ce garde-fou de démo ne modifie pas
les règles ou la transparence en jeu manuel. Banc réel : trajet
autopiloté de 742 pas et 5 vrais contacts, arrêt avant le mur ; démarrage
natif de la démo et retour au titre testés avec un profil temporaire
inchangé. Les captures et résultats sont dans Arcade-Prisme/.

### Voyage du vaisseau et transport musical

Entrée expérimentale : **SAS PRISME / EFFACEMENT 6** au titre.
Pack de deux salles en mémoire, aucun fichier de campagne modifié.
Six cibles avant déverrouillage du sas ; ouverture des vantaux
sur 72 pas. Résonance apparaît déjà dans la perspective de la
première salle, puis prend le relais en conservant les vies, la
bille et l'horloge. Les sorties et reprises restent isolées des
records et du profil de campagne.

Trace de commandes légales : `test-Arcade COMMANDES.txt` ; rejeu natif
`RICOCHEY_QA_TRACE_ARCADE=COMMANDES.txt --essai` (variable de QA pour
l'exécutable, et `RICOCHEY_QA_MESURE=oui` sans capture pour mesurer).
Victoire aux deux salles, 2 678 pas, 6/6 cibles, 5 vies.
Le premier banc du trajet : 1 320 / 1 320 présentations sur M5,
aucun intervalle au-delà de 25 ms à 2 200 × 1 380 / MSAA 4×.
Voir aussi [la direction artistique](../../docs/design/ARCADE-PRISME.md).

`HorlogeMusique.hpp` sépare intentions, pont et mix de la voix du
voyage. Le callback audio règle la phase sur la mesure réellement
lue, pas sur les deux ou trois mesures déjà préparées par le worker,
et n'alloue pas de voix. Les deux bords de chaque note rejoignent
zéro ; la couche boost est lue aux temps. Aucun reset de la lecture
lors du raccord. Tests du transport et de ses fondus dans `tests/Horloge.cpp`.

Le rejeu natif avec la musique rendue par le callback a enregistré
4 ponts et 5 états actifs du voyage (approche, travail, pression,
passage, résonance) avant l'arrêt automatique au bilan. L'état
d'arrivée a son test unitaire ; son écoute après le bilan n'a
pas été validée. Durant ce passage : 1 320 / 1 320 présentations,
p95 16,667 ms, trois intervalles de 33,333 ms. Cela ne suffit pas
pour attribuer les écarts au son. L'écoute humaine reste à faire.

### Essaim et pharmacie de bord

Troisième section reliée, pont de maintenance : deux files de drones
coulissent et laissent un couloir de passage. La raquette peut choisir
la charge de Percée ; une fois la zone dépassée, la charge non
ramassée s'efface sans ramassage tardif. En rejouant les commandes,
les deux choix mènent au bout ; dans la branche chargée, un drone est
effectivement détruit pendant la Percée. Deux raccords de section,
aucune vie perdue et aucun enregistrement dans le profil. La version
avant l'habillage des pilules a présenté 1 833 / 1 833 images sur le
passage sans charge à 2 200 × 1 380, sans intervalle >25 ms ; ne pas
attribuer cette mesure à la toute dernière passe visuelle.

Tous les bonus visibles utilisent maintenant deux familles de solides
3D originaux (6 gélules, 7 profils de comprimés/fallback). Les 13
signatures modulent la coque, les reflets et la dispersion de la
couche périphérique ; la visée centrale et les collisions sont
inchangées. 6 signatures sur 13 ajoutent un échantillonnage radio
à mélange borné, sans modification du volume système. Le mode
confort garde les objets sans ces distorsions. Tests de profils,
audio et simulation verts ; pas d'écoute subjective certifiée.
Binaire et journaux dans Essaim/ du dossier d'essai. Rien publié.

## 0.1.3 en essai : mise à jour interne

Depuis le titre : **Options → Mise à jour**, ou **U**. La recherche est
manuelle ; aucun accès réseau au démarrage ni pendant une partie. Le jeu
ne retient que les versions macOS plus récentes du dépôt de diffusion et
le ZIP exact qui leur correspond. L’installation demande confirmation.
L’archive est contrôlée par taille et par SHA-256 publié par GitHub ; le
bundle extrait doit avoir la version attendue, l’identifiant Ricochey
et une signature locale valide. L’authenticité repose sur le dépôt de
diffusion HTTPS : la signature actuelle est ad hoc, pas une signature
éditeur indépendante ni une notarisation Apple.

L’ancienne application reste en secours après l’échange atomique. Si
macOS refuse la relance, le jeu tente l’échange inverse. Les réglages
et la progression restent dans Application Support. Une copie non
inscriptible n’est pas écrasée ; installer d’abord dans Applications
ou dans le dossier Applications du compte. Tests de sélection,
intégrité, échange et restauration : tests/MiseAJour.sh.

### 0.1.3 build 5 : accueil, cockpit et coque

Accueil natif simplifié avec deux entrées principales (campagne et Sas
Prisme) et les commandes visibles. Le cockpit habille le pourtour sans
toucher la zone centrale protégée (test à trois tailles). La projection
utilise désormais la position réelle de l'œil sur le rail sécurisé ;
le décalage d'approche ne change ni les ouvertures ni leur animation.

La limite d'avance est posée avant le pas de simulation : un mur
plein ou un obstacle impossible à contourner retient le vaisseau,
même en boost. Le corridor prend un axe réellement libre pour passer
une ouverture décentrée ou contourner un obstacle, au lieu de passer
par sa matière. Le fondu reste uniquement graphique. Les rayons
sur obstacles inclinés sont testés dans les axes du maillage.
Les quatre trajectoires de référence du moteur inchangé conservent
leurs empreintes ; les trois campagnes complètes et 52 transitions
Infini passent avec la protection active. Le test Coque vérifie
l'arrêt de part et d'autre du plein, puis l'ouverture et le contour.

## Relief 3D

Les parois latérales et le plafond sont découpés uniquement autour de l'onde
active. Dans cette zone, le shader déplace les sommets du maillage et recalcule
les normales. Les parois reculent jusqu'à 68 cm ; les bords, rails, portes, sol
et volumes de collision restent fixes. La réflexion reçoit le même relief.
Le mode Confort reste à plat et ne prend pas le chemin de tessellation.

## 0.1.4 en essai : vibrations et pont de départ

Le titre ne présente que Voyage et Infini. Le clavier, la croix et le clic
suivent les mêmes actions. Les niveaux hérités restent dans le Voyage,
mais les entrées de l'ancien menu d'épisodes et sa démo ne sont plus
exposées au titre public.

Deux fronts d'onde peuvent traverser les parois simultanément, sans remise
à zéro visuelle. Les contacts et les ramassages déterminent leur origine.
L'horloge des effets lit la phase publiée par le rappel audio de lecture :
les rails, la flexion du feuillage et la force du relief suivent le temps
musical. L'effet retombe quand la musique est coupée ; Confort neutralise
le mouvement lié au rythme. Les collisions et le tracé ne suivent pas le
tempo.

L'arrangement adapte sa couche aux chapitres et polarités sans couper la
pulsation. Les gestes de jeu déclenchent des accents courts, calés sur
une subdivision ; par exemple un choc, une capsule et un noyau de boss
n'ont pas la même réponse. Il s’agit d’un moteur original inspiré du
principe de musique interactive, pas d’une intégration iMUSE de LucasArts.

### Circuit de démonstration public

« Démonstration » au titre lance un circuit de trois minutes sur les
ateliers FERRO ; ce n'est pas le mode Voyage complet. Le pilote emploie
les commandes, les rebonds et les collisions du jeu. Poussées courtes au
début des ateliers uniquement quand tout le volume est dégagé (y compris
la distance de décélération). Jamais d'avance ni de boost lors d'une
relance. Les portes et les cargos peuvent arrêter ou faire rebondir la
bille ; la garde Démo n'a pas changé. Le premier atelier de présentation
contient de vrais objets, visibles et collectés par la raquette : vie,
bouclier, capsule bleue et multiplicateur. Le circuit ne lit pas le point
de reprise du Voyage et n'écrit ni record ni progression. Échap, clic ou
commande de manette ramènent au titre. Le mode Confort reste appliqué.

Le test `Presentation` joue les 21 600 pas sans raccourci dans trois
formats. Il exige une vraie accélération, au moins trois types de
collectes, aucune garde déclenchée et aucun déplacement latéral de
l'œil pendant les poussées (Normal et Confort).

Repère pour un futur plan extérieur (non branché) : le tout premier
atelier ne contient aucun volume de collision avant 1 387 cm, et les
trois formats parcourent 72–690 cm des pas 40 à 115. Un plan fixe en
plongée, latéral et hors gabarit d'une navette, peut préparer son passage
dans ce secteur puis couper au cockpit avant le premier volume. La
durée de ce tronçon rapide n'est que 0,625 s : on peut ouvrir le plan
avant ce tronçon ou revenir au cockpit après lui, pas promettre un long
survol. Aucune mise en scène dans le jeu piloté.
Sur l'application compilée avec `RICOCHEY_QA=1`, lancer
`RICOCHEY_QA_CHOIX_VOL=demo ./Ricochey.app/Contents/MacOS/Ricochey --essai`.
Cet essai déclenche l'action du titre puis teste Échap. Ajouter
`RICOCHEY_QA_DEMO_COMPLETE=oui` laisse les trois minutes se dérouler en
temps réel et vérifie le retour naturel au titre.

### Navigation du pont avec une manette

La croix ou un stick parcourt les mêmes commandes que Tab : Voyage,
Infini, Voir la démo, Aide et Options (et Nouveau quand une reprise existe).
A active la commande surlignée, B revient à l'accueil ; dans le menu Pause,
B et le bouton Menu reprennent le vol. A continue de commander l'avance
et B le boost en jeu. Un bouton tenu pendant la confirmation d'un écran
est ignoré comme commande de vol jusqu'au relâchement. De même, maintenir
A en ouvrant la démo ne l'interrompt pas ; un nouveau geste la quitte.

La recette `RICOCHEY_QA_MANETTE=compact` ou `paysage`, avec
`RICOCHEY_QA_VOYAGE_LONG=oui`, sur le binaire QA lancé avec `--essai`,
envoie des états synthétiques au routeur qui reçoit normalement
GameController. Elle contrôle l'accès aux menus, la navigation dans les
options, l'ouverture et la sortie de démo, les changements d'écran sans
avance/boost parasite et le départ du Voyage de 160 sections. Les mesures
ne remplacent pas un essai d'une manette physique connectée.

### Premiers gestes du Voyage

Dans le sas initial, la plaque existante indique d'abord comment viser,
puis comment renvoyer la bille vers les six cibles. Elle affiche la
commande d'avance au moment où le sas est ouvert. En cas de bille collée,
« Relance » a priorité sur l'objectif courant. Pendant un duel, la plaque
distingue modules restants, vantail en mouvement et passage effectivement
ouvert. Aucun panneau ne vient couvrir la trajectoire ; les textes sont
visibles en mode Confort et traduits dans les trois langues.

### Ferrures Metal du cockpit

Les deux supports anodisés de la verrière sont un vrai volume : corps
chanfreiné, joint sombre, lames d'accès et têtes de vis en relief. Le modèle
Mac reste dans les bords de l'image, ne masque pas l'axe du vaisseau et ne
sert ni aux collisions, ni aux ombres/réflexions du sol. Une seule commande
dessine les 340 triangles. Le léger parallaxe correspond au décalage réel
de l'œil devant une ouverture ; Confort fixe les pièces à l'œil et réduit
leur éclat, sans basculer le cockpit vers une version plate.

Pour comparer sur le binaire QA, utiliser `RICOCHEY_QA_POSE=cockpit-paysage`
(1100 × 690) ou `cockpit-compact` (440 × 680) et `RICOCHEY_CAPTURES`. Ajouter
`RICOCHEY_QA_COCKPIT_3D=non` pour figer la même scène sans les supports,
ou `RICOCHEY_QA_FX=confort` pour vérifier la version atténuée. Les poses
figées n'emploient pas la phase audio en direct, pour pouvoir comparer les
pixels au centre. `tester.sh` inclut les limites de projection et de
parallaxe du maillage.

### Lisibilité du multibille dans le mirage

Le mirage d'écran ne doit ni déplacer ni reproduire le contour d'une bille.
Le masque couvre maintenant les sphères visibles du moteur (jusqu'à six,
balles réelles de la simulation), à leurs tailles projetées. La somme du
déplacement du décor et de ses franges colorées est bornée pour ne pas
aller chercher la texture d'une bille voisine. Aucun calcul de projection
supplémentaire en images sans mirage ou en Confort. HUD, collisions,
maillages de jeu et éclairage de la scène inchangés.

Recette sur une app QA, sans sauvegarde : `RICOCHEY_QA_MIRAGE_MULTI=oui`,
`RICOCHEY_QA_ARCADE=orbites`, `RICOCHEY_QA_POSE=cockpit-paysage` (ou
`cockpit-compact`) et `RICOCHEY_CAPTURES`. La recette ajoute deux sphères
dans le rendu natif de la pose figée, jamais dans la partie. Comparer les
cinq PNG `avant apres sans confort confort-sans` avec
`tests/ComparerMirageMulti.py`. Ancien masque : `RICOCHEY_QA_MASQUE_MULTI=non` ;
sans effet : `RICOCHEY_QA_ECRAN=non` ; confort : `RICOCHEY_QA_FX=confort`.
La preuve vérifie aussi que le décor périphérique réagit encore.

### Vitrail et visions du Vortex

Une ferronnerie d'observatoire fictif : œil de capteur unique, chemins
triangulaires, pilastres adossés et séquenceur analogique. Le relief de
base reste assombri. À la collecte, la vraie capsule sélectionne une
famille : prisme/bouclier → œil, rangée/percée → pyramide, orbites →
piliers, courant/ralenti → séquenceur. Si le joueur quitte l'atelier,
l'apparition est calculée contre les parois près du point de collecte,
sans déplacer le maillage ni modifier le tunnel jouable. Aucun accent
de chapitre ne crée cette apparition. Le mode Confort garde le relief
inerte, sans scintillement musical ni vision de capsule.

Les 1 004 triangles sont des objets du monde et restent en dehors du
gabarit de vol, sans collision ni élément ajouté au HUD. Le relief
opaque du Vortex est également visible dans le reflet du sol ; une
vision temporaire, hors du Vortex, ne modifie pas la profondeur. Une
commande par passe et par section visible ; aucun autre asset à charger.
Le timbre lumineux du séquenceur exploite la phase audio, avec une
amplitude de modulation bornée `0.07`, jamais de flash global.

Recette native (binaire QA, `--essai`) :
`RICOCHEY_QA_POSE=vitrail-paysage` ou `vitrail-compact`, `RICOCHEY_CAPTURES`,
et `RICOCHEY_QA_VITRAIL_CAPSULE=shield|pierce|multi|slow` pour collecter une
capsule de recette au centre. `RICOCHEY_QA_ECRAN=non` isole la réaction des
parois du mirage d'écran. `RICOCHEY_QA_VITRAIL_REACTION=non` conserve la
collecte et son effet de jeu, mais coupe la réaction du vitrail.
`RICOCHEY_QA_FX=confort` doit être identique quel que soit cet interrupteur.
`ComparerVitrail.py` vérifie la séparation des motifs et la mire sur les
paires de captures nommées `shield / shield-sec`, `pierce / pierce-sec`,
`confort-shield / confort-shield-sec`. Le test portable confirme aussi
les deux balises existantes de l'Observatoire, sans capsule synthétique.

### Visions d'arcade sur les dalles
La capsule Ralentissement projette une poursuite (disque jaune, trois
points, deux sondes originales) ; la capsule Percée efface des lignes
lumineuses. Dessin uniquement dans le matériau du plancher, entre ses
joints, depuis le point où la capsule a été ramassée. La séquence ne
boucle pas, disparaît avant d'atteindre le cockpit et reste absente en
Confort. Il n'y a pas de sprite, de musique importée ni de collision.

Recette A/B : reprendre les poses du vitrail, avec
`RICOCHEY_QA_VITRAIL_REACTION=non`, `RICOCHEY_QA_ECRAN=non`.
Employer `RICOCHEY_QA_VITRAIL_CAPSULE=slow` à
`RICOCHEY_QA_ILLUSION_AGE=.58` (`slow`, `sec`, `confort`,
`confort-sec`) et `1.94` (`slow-fin`). Pour `pierce` et
`pierce-sec`, employer la capsule `pierce`, âge `1.0`.
Les témoins `sec` ont `RICOCHEY_QA_ILLUSION_SOL=non` et les poses Confort
ont `RICOCHEY_QA_FX=confort`. Chaque pose collecte vraiment la capsule
de recette avant de figer les autres effets. Sous les deux sous-dossiers
`paysage` et `compact`, mettre le PNG de chaque cas dans un dossier du
même nom. `tests/ComparerIllusionSol.py racine` valide les limites du
changement de pixels et l'identité Confort.

### Lumière du tunnel sur les ferrures

Le cockpit reprend la couleur des rails proches dans un reflet
analytique. Le rayon réfléchi traverse la paroi latérale ; son écart
aux deux rails hauts/bas de ce côté gouverne la réponse de l'alu.
La rugosité élargit la réponse et la distance l'atténue. Le grain
d'usinage suit la pièce et s'efface avant de produire un moiré sur
un petit écran. En Confort, la reprise des rails est neutre et
atténuée. Aucun nouveau maillage, tirage, texture, volume ou HUD.

Sur les mêmes poses natives `cockpit-paysage` et `cockpit-compact`,
`RICOCHEY_QA_COCKPIT_LUMIERE=non` restaure le matériau précédent sans
enlever les ferrures ni changer le cadrage. La recette
`tests/ComparerCockpitLumiere.py` attend `nouveau`, `ancien`,
`confort` et `confort-ancien` sous chaque dossier de pose ; elle contrôle
la présence des deux changements périphériques et exige une égalité
RGB exacte du corridor central. La comparaison porte sur deux versions
FERRO, sans revendication d'identité à Unreal ni de cadence Windows.

### Retours lumineux et Confort

Les gains d'exposition et les aplats de choc/perte/victoire ne
s'appliquent plus à la scène entière. En mode normal, quatre filets
sur le bord, les fronts, les particules, les fissures locales et les
distorsions de capsule restent distincts. La lumière locale d'un contact
monte sur 75 ms, s'éteint au bout de 420 ms, et le contact suivant ne
redémarre pas la source avant 560 ms. Les vrais contacts et tous les
effets de gameplay continuent à être traités à leur fréquence ordinaire.

En Confort, la poussée ne change plus la focale ni le recul de la
caméra ; la vue utilise toujours le couloir dégagé. Pas de signal
lumineux impulsif, de gain d’exposition
événementiel ni de reflet de choc. La fissure garde son tracé, pas
son pic lumineux. Les indicateurs d'instruments restent disponibles.
Le libellé de thème historique `strobe` commande un sinus à 7 radians/s
(≈1,11 cycle/s), pas un stroboscope à 7 Hz.

Recette dans le binaire QA : pose `cockpit-paysage` ou `cockpit-compact`,
`RICOCHEY_QA_STAGE=5`, `RICOCHEY_QA_FX=normal|confort` et
`RICOCHEY_QA_RETOUR_LUMINEUX=temoin|intense`. La recette fige la caméra,
stimule les retours graphiques (chocs successifs, capsule, poussée,
perte et victoire) sans écrire de score ni modifier la partie. Le
binaire prend sept images `Retour-02.png` à `Retour-08.png`. En mode
Normal, fixer aussi `RICOCHEY_QA_ARCADE=boost` dans les deux cas pour
comparer les effets à angle égal ; en Confort laisser cette variable
absente, afin de vérifier aussi que la poussée ne zoome pas. Nommer
les dossiers `paysage-temoin`, `paysage-intense`,
`paysage-confort-temoin`, `paysage-confort-intense` (et `compact-…`).
`tests/ComparerConfort.py` vérifie les écarts du cas fixe, pas les
mouvements de toute la campagne. Ce contrôle n'est pas une
certification et ne remplace pas un test de tous les niveaux.

### Console d'accueil R-01

Le paysage sépare la verrière et les deux commandes de vol. À
440 × 680, la même verrière précède le pupitre vertical, avec
Démo (vol automatique), Aide et Options sur une rangée distincte.
Le titre public ne donne pas accès aux anciens Épisodes. Les Options
gardent leurs réglages et leur retour, dans la même livrée du pupitre.

La plaque « Version / Build » lit les deux champs de l'application
lancée, `CFBundleShortVersionString` et `CFBundleVersion`. Sans
métadonnées de bundle (outil de test sans .app), le rendu ne fait pas
apparaître un faux numéro. Le fichier `ressources/Pont-R01.jpg` est une
prise Metal du Vortex (build 29, base `70e17a8`) avec tableau et
spectacle éteints, hors galeries : `RICOCHEY_QA_POSE=vitrail-paysage`,
`RICOCHEY_QA_TABLEAU=non RICOCHEY_QA_SPECTACLE=non`, export JPEG 87.
Les seuls éléments animés du titre sont cinq petits témoins du cadre,
fixes en Confort. Aucune autre source d'image n'est requise.

Vérifications : `tester.sh` (parcours de clic/focus et reprise en
français, anglais et espagnol, quatre tailles), puis binaire
avec `--essai` et `RICOCHEY_QA_CLAVIER=oui` en compact, ou
`RICOCHEY_QA_MANETTE=paysage RICOCHEY_QA_VOYAGE_LONG=oui` avec manette
simulée. Le clic Infini passe par les vrais hit-tests du titre dans
la recette `RICOCHEY_QA_CHOIX_VOL=infini RICOCHEY_QA_FANTOME_VOL=oui`.
Le dialogue système de confirmation de Nouveau Voyage et la politique
de reprise restent inchangés ; la recette de menu contrôle la zone
dédiée, pas la validation du dialogue par un profil réel.

## 0.1.5 · build 50
- Les 16 visions restent visibles 3,5 s de plus. Les faces des sas et des
  obstacles reçoivent le relief lumineux, et l’optique périphérique réagit
  sans déplacer l’œil du joueur ni la visée.
- Les durées de jeu et du son, les collisions, les sauvegardes et les
  paramètres du mode Confort restent inchangés.
- Les capsules ramassées par la bille et la reprise V3 sont des essais
  séparés, non activés dans cette préversion.
- macOS 15 et Apple Silicon ; téléchargement direct, non notarié.
