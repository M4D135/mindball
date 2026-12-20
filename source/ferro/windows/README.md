# Ricochey FERRO — Windows x64, candidat privé 0.1.11 (56)

## Essayer le candidat

1. Fermer le jeu. Décompresser le ZIP dans un dossier neuf. Conserver ensemble
   `Ricochey.exe` et `Ressources`. Garder le dossier précédent pour revenir à cette version.
2. Pour un essai sans risque pour le profil principal, utiliser un compte Windows de test.
   Le jeu retrouve les sauvegardes du compte même en changeant de dossier d’extraction.
3. Ouvrir `Ricochey.exe`. Vérifier **0.1.11 (56)** dans le titre. Aucune mise à jour
   automatique ni installation n’est nécessaire. Le binaire est sans signature Authenticode.
   Respecter les avertissements de Windows.

Au pont, choisir Voyage avec `1`, Infini avec `2` ou la Démo avec `D`.
En vol, viser à la souris, servir et avancer avec le clic gauche ou Espace,
accélérer avec le clic droit ou S. Échap met en pause. R reprend au dernier
sas du Voyage et T ramène au pont.

La bille reste dans sa trajectoire entre les contacts. Une onde en relief
naît à l’impact et gagne les surfaces voisines. Les capsules modifient
l’aspect du tunnel et le mixage. Le Voyage superpose des motifs musicaux
selon l’allure, les prises et les objectifs. Les sols d’Infini varient
selon l’atelier. La Démo montre les rebonds, le boost et les prises.

## Configuration directe

La configuration directe intègre le virage de la section 2 au Voyage,
la reprise et l’attente de sauvegarde avec fenêtre réactive. Elle prépare
les 40 textures à la construction et réutilise les shaders compilés pendant
la session. La limite DXGI à une image s’applique uniquement à WARP.

Depuis la racine du dépôt, sur un compte Windows de test vierge avec
Visual Studio, CMake et Python, exécuter les commandes suivantes.

```powershell
cmake -S source/ferro/windows -B build-direct -A x64 -DRICOCHEY_VOYAGE_DIRECT=ON
cmake --build build-direct --config Release --target Ricochey FileVoyageV3
ctest --test-dir build-direct -C Release --timeout 120 --output-on-failure --no-tests=error -R '^(accueil_cockpit_windows|reprise_voyage_windows|hud_cockpit_windows|demonstration_trois_minutes|manette_xinput_fenetre|depot_ordre_arret_erreur)$'
```

Le client direct utilise le profil de jeu dans
`%LOCALAPPDATA%\Estrasse\Ricochey FERRO` et le réglage de croisière de
l’utilisateur. Garder le client C1 et son profil temporaire pour les essais
sur une machine personnelle. Le menu du laboratoire, le pilote de recette
et le ralentissement artificiel sont absents du client direct.

L’option facultative `--diagnostic-gel` active un journal local circulaire
de 1 024 mesures dans `%TEMP%\Ricochey-Voyage-C1\Gel-C1.csv`. Les deux
clients partagent cet emplacement. Une nouvelle session de diagnostic
refuse d’écraser un reçu existant. Archiver le fichier avant de relancer.
Sans cette option, le journal reste fermé.

## Rendu et commandes

Le client Win32/Direct3D 11 réutilise sans conversion la simulation à 120 Hz, les sections, la caméra, le
contour des portes, les 12 maillages source, les capsules, les effets de jeu
et le mixeur à transitions musicales. Le logo multitailles est intégré à
l’exécutable et à la fenêtre. Les portes, obstacles et bonus restent
liés à la simulation. Le fondu utilise une prépasse de profondeur, sans
modifier les collisions. Le vaisseau s’arrête devant une cloison entière,
et la vue du cockpit garde son axe au passage normal des portes. Une bille collée bloque le mouvement. Un choc fait tomber le turbo.
Le mode confort conserve les silhouettes et retire la distorsion appliquée à la matière.

Le shader HLSL reprend les mêmes maillages et PNG de base/normal du Mac,
les plantes 3D de la serre, le damier, l’environnement HDR et les ombres de
contact du sol, ainsi que le maillage géométrique de l’onde. Les masques
ORME et les distorsions écran de la composition Mac ne sont pas encore
portés. Le miroir est un rendu Direct3D HDR séparé : mêmes objets, moitié
de la résolution, éclairage, clipping au niveau du sol, puis filtrage des
reflets selon rugosité. Le halo à quart de résolution et l’étalonnage arrivent
après le rendu HDR. La manette XInput et la Démo sont disponibles.
La version Windows est distribuée sous forme de ZIP. Pour changer de version,
extraire le nouveau ZIP dans un autre dossier et conserver ensemble
`Ricochey.exe` et `Ressources`. Le jeu ne télécharge pas de mise à jour.

Pour passer du paysage au portrait, redimensionner la fenêtre. La touche
`D` au titre lance la Démo. Le format physique de la partie reste celui
du départ jusqu’au prochain vol.

Le son passe par le mixeur commun et WaveOut. Les marqueurs de tempo
remontent quand WaveOut restitue un tampon. L’écoute sur les haut-parleurs
et la synchronisation avec les effets restent à vérifier sur la machine cible.

## Modes

- **Voyage** (`1`) relie sept chapitres et 160 sections, du sas à la
  sortie, avec trois boss à ouvrir, embranchement Azur/Ambre et motifs
  musicaux associés. 18 km, soit 60 minutes théoriques à 5 m/s, avant
  arrêts et accélérations. On ne retourne pas au titre entre les sections.
- **Infini** (`2`) prépare uniquement le secteur courant et le suivant.
  Une nouvelle partie et `R` génèrent un nouveau parcours.
Le **pont de départ** présente les deux vols, en deux colonnes sur une fenêtre large et empilés sur une fenêtre étroite. Clique sur une carte ou sélectionne-la aux flèches puis valide avec Entrée. Tab et Maj+Tab parcourent les commandes du pont. Aide et Options restent accessibles depuis le pont. La verrière utilise la pose originale de la Serre du Mac, recadrée avec le même ancrage dans les deux orientations. Sans image, la coursive de secours reste disponible.

**Démo · 3 min** (bouton du pont, raccourci `D` au titre) lance un aperçu
guidé, sur la même graine que le Mac. Le pilote accélère et compose avec
les mêmes murs, portes et obstacles que le joueur. Elle ne démarre pas seule et ne modifie pas
la sauvegarde du Voyage. Échap, une touche ou un clic retourne au pont.

Une manette compatible **XInput** peut choisir un vol à la croix et confirmer
avec A. Les sticks visent, A/RT/RB lancent et avancent, B/X/LT/LB commandent
le turbo, Menu met en pause. A, B ou Menu reprennent ; Y depuis la pause
rend le pont (T au clavier). Un nouveau geste à la manette quitte la Démo.
Une pression tenue au branchement ou au changement d’écran ne déclenche
pas un geste involontaire. La souris reprend la visée si tu la déplaces.
Les menus natifs Aide et Options gardent leurs propres commandes Windows.

En jeu, le cockpit affiche le chapitre, la section, les cibles ou sceaux et
les indications du parcours, ainsi que l’état de la propulsion et des vies.
`C` adoucit les accents de la console, sans déplacer ni masquer les informations.
Le Voyage indique quoi faire avant la première volée, pendant un duel ou à la réouverture physique du sas. Le menu Options → Langue de l’aide en vol permet de lire ces conseils en français, anglais ou espagnol pour la session.
Le jeu compose cette couche après le rendu 3D : les effets de lumière n’altèrent
pas les textes. Les ferrures latérales partagent le maillage 3D du Mac, en une passe distincte du reflet du tunnel. Leurs matériaux bronzés, sombres et aluminium répondent à la lumière du décor ; le mode Confort annule leur parallaxe. Le style et les informations suivent le Mac, mais le rendu des
facettes et la typographie ne cherchent pas encore une égalité pixel par pixel.

**Nouveau Voyage** (bouton sur la carte Voyage, `N` ou menu *Jouer*) demande confirmation avant de
remplacer une partie. `R` reprend au dernier sas pendant un Voyage.
Au lancement, les flèches choisissent un vol et Entrée valide le choix ;
aucun épisode de test ne se lance par défaut.

L’édition publique enregistre les parties sous
`%LOCALAPPDATA%\Estrasse\Ricochey FERRO`. Voyage C1 utilise un profil
de test distinct sous `%TEMP%\Ricochey-Voyage-C1`. Windows peut nettoyer
les fichiers temporaires. Le format versionné est commun avec le Mac. On sauvegarde au départ et à chaque sas franchi, pas au milieu
d’une collision. Le score, les vies, la polarité, le bouclier et le temps
sont relus ; Infini ne modifie pas ce fichier. La file d’écriture prépare
un fichier voisin, le vide avec `FlushFileBuffers`, puis le remplace sur
le même volume avec `MoveFileExW`. Un fichier illisible ou un checkpoint
modifié par une autre partie n’est jamais écrasé par-dessus. Pas de service
de synchronisation entre appareils, ni de garantie testée après panne
électrique.

## Construire

Windows : Visual Studio 2022 avec l'environnement C++ de bureau, CMake et
Python 3. Depuis la racine du dépôt :

```powershell
cmake -S source/ferro/windows -B build-ricochey-win -A x64
cmake --build build-ricochey-win --config Release
ctest --test-dir build-ricochey-win -C Release --output-on-failure
Get-Content build-ricochey-win/Ricochey-WARP.txt
```

Depuis macOS/Linux, avec LLVM-MinGW UCRT sur le PATH (ou `CXX_WINDOWS`) :

```bash
bash source/ferro/windows/construire.sh /tmp/Ricochey-Windows
```

Le paquet comprend `Ricochey.exe` et le dossier `Ressources` voisin. Aucun
installateur ni administrateur requis. Le chemin de ressources vient du
chemin de l'exécutable, pas du répertoire courant.

## Qualifier sur un vrai PC

- Faire le test WARP hors écran de CTest : compilation HLSL par D3DCompiler
  47, lecture des vrais pixels dans les trois modes, 240 pas dans l’épisode
  et vérification du premier raccord d’Infini. Le test séparé de reprise
  lit et remplace un fichier témoin isolé, sans accéder au profil réel.
- Refaire sans `--warp` et contrôler le reçu DXGI. Vérifier le modèle, les
  identifiants du constructeur et du périphérique, ainsi que `admissible_materiel=1`.
  Une demande matérielle seule ne prouve pas quel adaptateur a été utilisé.
- Ouvrir `Ricochey.exe`, jouer avec la souris, clic/Espace/Q pour avancer,
  clic droit/S pour booster, Échap pour mettre en pause. Le menu *Jouer*
  ouvre Voyage (ou sa reprise), Nouveau Voyage et Infini. C désactive les distorsions ; M coupe
  le jeu sans modifier le volume système. Qualifier focus, taille de fenêtre,
  collision et fondu de près, puis écouter le son et parcourir les sept chapitres.
- Le test hors écran n'atteste ni la fluidité en fenêtre, ni la manette, ni
  le son audible, ni la parité visuelle avec Mac/Unreal.

La compilation croisée ne remplace pas ces essais. Ne pas publier ce
candidat comme une version Windows finalisée.


## Comparer la serre à la version pilote

Sous Mac, compiler avec `RICOCHEY_QA=1`, lancer l'exécutable avec
`--essai` et les variables `RICOCHEY_QA_POSE=serre`,
`RICOCHEY_QA_TABLEAU=non`, `RICOCHEY_QA_AA=non`, et
`RICOCHEY_CAPTURES` vers un dossier existant. Le moteur écrit
`Pose-Serre-Metal.png` dans le dossier. Sous Windows, configurer CMake
avec `-DRICOCHEY_PARITE_QA=ON` puis lancer CTest. Comparer les journaux
(position, inventaire de la scène, résolution) puis les images :

```bash
python comparer_captures.py Pose-Serre-Metal.png Pose-Serre-D3D.bmp
```

Le lecteur PNG requiert Pillow ; la vérification BMP/BMP n'a pas de
dépendance externe. Les contrôles séparés sans plantes, sans miroir ou sans relief détectent une régression où la géométrie ne se
dessinerait plus. Une pose comparable n'implique pas l'égalité des pixels.


### Qualification de campagne

Le banc `ControleVoyage` (non inclus dans le ZIP) exécute le même
`tests/PlaytestVoyage.cpp` que le Mac pilote. La CI le lance en paysage 1100×690
et compact 440×680 : 160 sections, trois boss, validations des véritables sas,
sans turbo, sans invulnérabilité, et seulement des gestes de raquette d’amplitude
limitée. C’est une qualification automatisée de la simulation, pas une course
jouée par un humain ni un relevé de performance graphique sur carte physique.
Le compact couvre désormais les trois fenêtres où le générateur historique
choisit une trajectoire sans issue. Le banc calcule sur des copies les commandes
des séquences de secours et envoie les gestes retenus au vrai noyau, sans
écrire dans l’état du jeu. L’ancien générateur (`ControleVoyage -3 compact`)
reste accessible pour diagnostic. Le rejeu d’une trace complète s’effectue avec
`ControleVoyage -3 paysage|compact TRACE rejouer` (traces non distribuées).

Les quatre petits arrondis des ouvertures rectangulaires utilisent le même contour
que les collisions, jusqu’aux deux faces. La tranche reste mate à l’avant
comme à l’arrière, sans liseré ajouté ; l’entrée seule a un léger satiné non émissif. Rond, triangle et losange gardent leur
profil d’origine.

Infini choisit l’arrangement de l’atelier ; trois partitions originales
s’enchaînent sur la mesure sans redémarrage du fond musical. La qualification
vérifie la production PCM par le vrai mélangeur, distincte d’une mesure de
sortie WaveOut ou d’une écoute sur le PC.

Les visions des capsules durent entre 5,5 et 9,5 secondes selon leur type ;
les pouvoirs, collisions et vitesses de la simulation ne changent pas.
Confort masque les visions et leur traitement audio.

La première ouverture d’Épisode 1 partage les nouveaux décalages X/Y du
pilote ; son chant de 60 cm reste détaché du plafond et de la paroi.

### Barèmes et reprises locales

Le nouveau Voyage et Infini utilisent le barème FERRO 2. Un Voyage classique
repris continue avec son barème d’origine. Les fichiers V1 et V2 restent
distincts du nouveau point V3, `Voyage-Prisme-Loot3.sauve`. En présence
d’un V3 actif, le pont propose de reprendre celui-ci en premier. Un ancien
Voyage en cours reste accessible séparément. Un fichier illisible est
signalé sans être effacé. Les points sont communs aux versions directes du
même compte sous `%LOCALAPPDATA%\Estrasse\Ricochey FERRO`.

### Visions du tunnel en volume (Direct3D)

Le port du champ de sommets Metal (pilote `b9335b1`) utilise une grille
de 14 × 72 uniquement sur les quatre peaux du tunnel pendant une capsule.
Le champ est en coordonnées monde, avec les mêmes attaches aux seize sas
proches et la même déformation au raccord des faces. Le miroir et la passe
principale utilisent le même état. Il ne modifie ni les objets, ni l'œil,
ni les collisions. Le shader ancien de phase capsule n'est pas empilé
sur ce champ ; les deux passes continuent à utiliser les effets non
capsule et l'onde physique existante. En Confort, aucun déplacement.

`verifier_transe.py` compare le vrai exécutable WARP après un PowerUp, avec
la palette seule désactivable côté QA, puis les retours à l'image témoin et
un témoin Confort. Ici le témoin est ensuite redessiné à état de jeu fixe :
la mesure ne prétend pas afficher des performances sur une carte physique.

### Transmission musicale de la Salle relais

Le port Windows utilise l'événement de simulation réel via
`Application::pas` → `son::pas`, puis sélectionne l'atelier dans
`musiqueJeu`. Aucun thème ou arrangement Windows n'est maintenu séparément.

En configuration `RICOCHEY_PARITE_QA=ON`, le test
`trois_partitions_infini_windows` vérifie également le vrai franchissement
de la Salle relais (sixième secteur, graine 27) avec les entrées Win32.
Le test `salle_relais_pcm_mixeur_windows` compare le PCM de l'arrangement
au témoin à l'aide du même banc que sur Mac. Aucune sortie audio physique
ni accélération graphique n'est nécessaire pour ces deux vérifications.
