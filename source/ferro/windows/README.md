# Mindball sous Windows x64

Conserver `Mindball.exe` et le dossier `ressources` côte à côte. Le jeu utilise Direct3D 11 (niveau 11.0), le compilateur de nuanceurs du système et WinMM. La préversion Windows préparée contient aussi les programmes graphiques compilés. Les réglages et le carnet se trouvent dans `%LOCALAPPDATA%\Mindball`.

La souris déplace la vitre. Un clic passe l’ouverture, le suivant lance la boule. Maintenir le bouton pour accélérer. Les flèches et Espace, ou un stick et A sur une manette XInput, donnent les mêmes commandes de base. En jeu, un appui bref sur A ou sur la gâchette droite donne le service. Un appui maintenu fait avancer le joueur. Relâchez le bouton après un changement de fenêtre pour reprendre la main. Échap met en pause et permet de consulter le carnet. N change la définition, R recommence la partie, F11 ou Alt+Entrée bascule le plein écran.

Brossez la bille au moment du service ou du renvoi avec la souris, les flèches ou le stick. Un geste vers le haut donne du lift, la bille monte puis plonge. Vers le bas, la coupe donne la courbe inverse. Un balayage latéral permet de contourner la garde et un geste en diagonale combine les deux effets. Pour jouer à plat, stabilisez la raquette avant le contact.

La jauge en haut à gauche suit la progression vers le gardien. Les huit perles en bas comptent les étapes de la nuit. En duel, le gardien reste dans le décor du lieu. Plus vous avancez, plus il se replace vite et tente de jouer dans l’espace que vous laissez libre. Les salles accessibles par jeton gardent leur propre décor.

Pour prendre un objet, déplacez la vitre vers son côté et touchez-le. Vous pouvez laisser passer les deux en restant au centre, même avec la vitre agrandie. En vol, laisser filer les deux objets ramène au couloir commun.

## Construire les deux versions ensemble

Initialiser le moteur et le cache Cargo selon le [guide du jeu](../../../README.md#construire). Le PC et le Mac partagent le catalogue de FERRO. Les fichiers de plans, les mentions et l’image du pont restent dans le jeu.

Depuis `source/ferro` sur un Mac Apple Silicon, avec les outils de développement Apple, Python 3, Cargo, les cibles Rust natives et `x86_64-pc-windows-gnu`, et les exécutables x64 de llvm-mingw dans le PATH, lancer les commandes suivantes. Choisir un nouveau répertoire de sortie pour Windows.

```sh
bash essai/trip/construire.sh /tmp/trip-mac
bash windows/tester-hote.sh /tmp/trip-mac
bash windows/construire.sh /tmp/trip-pc /tmp/trip-mac/Mindball.app
```

Le script importe la version, les maillages, les textures et les masques depuis le paquet Mac. Il génère les programmes HLSL à partir des sources Metal du même arbre. Reconstruire les deux versions après toute modification. Le test de l’hôte exécute sur Mac la partie C++ portable, dont la préparation des volumes des gardiens et des salles. Il ne fait aucun appel Direct3D.

## Tester le moteur sous Windows

Un troisième argument facultatif de `windows/construire.sh` désigne un dossier séparé pour les tests. Par exemple, ajoutez `/tmp/trip-essais` à la commande de construction Windows ci-dessus. Les huit programmes de test utilisent la bibliothèque Rust du jeu. Les trois premiers partagent aussi les fichiers objets du moteur.

Sous Windows, depuis ce dossier de tests, lancez les commandes suivantes dans PowerShell. Le premier programme vérifie les commandes, le service, la frappe au centre et au bord, la Colle, les rebonds, les passages et la lecture du carnet dans un profil temporaire neuf. Le second contrôle la prise à gauche et à droite, le refus au centre et le retour au couloir après un vol sans prise. Le troisième vérifie les écrans, leur transparence et la navigation.

```powershell
$profil = Join-Path $env:TEMP ([guid]::NewGuid().ToString())
& .\test-Hote.exe $profil
if ($LASTEXITCODE) { throw "Échec du test de l’hôte" }
& .\test-Produits.exe
if ($LASTEXITCODE) { throw "Échec du test de prise" }
& ".\test-Toile.exe"
if ($LASTEXITCODE) { throw "Échec du test de la toile" }
foreach ($suite in "Bonus","Trip","Secrets","Nuit","Rencontre") {
    & ".\test-$suite.exe" $profil
    if ($LASTEXITCODE) { throw "Échec de la suite $suite" }
}
```

## Vérifier le portage

Sous Windows, exécuter les contrôles ci-dessous dans PowerShell depuis le dossier contenant le jeu. Le premier produit trois images sans ouvrir de fenêtre visible. Le second joue dix secondes simulées et écrit la dernière image et l’état de la boule dans le dossier indiqué.

```powershell
$essai = Start-Process .\Mindball.exe -ArgumentList '--verifier-demarrage' -Wait -PassThru
$essai.ExitCode
$pilote = Start-Process .\Mindball.exe -ArgumentList '--pilote prisme 600 controles' -Wait -PassThru
$pilote.ExitCode
```

Le code de sortie attendu est 0. Pour vérifier les pixels, utiliser `windows/parite.py` sur chaque machine avec le paquet correspondant et un nouveau dossier pour chaque série.

```sh
python3 windows/parite.py capturer /tmp/trip-mac/Mindball.app images-mac
```

```powershell
py -3 windows/parite.py capturer .\Mindball.exe images-pc
```

Réunir les deux dossiers, puis comparer les PNG avec Python et Pillow.

```sh
python3 windows/parite.py comparer images-mac images-pc > differences.json
```

La commande de capture prépare 100 états reproductibles à 1280 × 720, avec la même section et les mêmes 110 images d’avance. Elle couvre notamment les cinq ouvertures et leurs matins, les transitions, les deux trônes, les seize bonus et les dix-neuf rencontres. La comparaison porte sur chaque pixel décodé, sans seuil de tolérance. Le code de sortie vaut 0 si tous les pixels des deux séries sont identiques, 1 si les pixels ou les dimensions diffèrent et 2 en cas d’erreur de lecture ou de série absente ou incomplète. Les polices système et la précision des pilotes peuvent produire des écarts. Une compilation ou un test du moteur de jeu seul ne valide pas cette comparaison.

Les contrôles Direct3D de la pause utilisent aussi les langues française, anglaise et espagnole. Pour contrôler le bouton de reprise, le titre et les quatre lignes d’aide dans les deux réglages de transparence, lancer ces poses depuis le dossier contenant le jeu.

```powershell
$initial = @{}
foreach ($nom in 'TRIP_LANGUE','TRIP_POSES_AVANCE','TRIP_SECTION','TRIP_PLEINE') {
    $initial[$nom] = [Environment]::GetEnvironmentVariable($nom)
}
try {
    $env:TRIP_POSES_AVANCE = '12'
    $env:TRIP_SECTION = '3'
    $env:TRIP_PLEINE = '1'
    foreach ($langue in 'fr','en','es') {
        $env:TRIP_LANGUE = $langue
        $argsJeu = "--poses pause-$langue prisme:3.35+v1+h60+pause,prisme:3.35+v1+h60+opaque 1280 720"
        $essai = Start-Process .\Mindball.exe -ArgumentList $argsJeu -Wait -PassThru
        if ($essai.ExitCode) { throw "Échec des poses pour $langue" }
    }
} finally {
    foreach ($nom in $initial.Keys) {
        [Environment]::SetEnvironmentVariable($nom, $initial[$nom])
    }
}
```

La toile portable affiche des lignes complètes préparées sur Mac, en français, anglais et espagnol. Le collecteur `interface/Imprimer.cpp` parcourt la pause (42 libellés), les offres de charmes, les messages d’aventure, les écrans de fin et la démo (336 entrées, y compris les fragments des scores et des compteurs). Il visite les huit étapes de la nuit et les deux orientations. L’exemple Rust `imprimer` de Ferro transforme chaque ligne en masque avec CoreText et le module `ferro_arcade::lettrage`. Il ne distribue ni fichier de police ni table de glyphes. Les masques de couverture sont intégrés dans la bibliothèque Rust. La couleur, le centrage, la taille et la composition sont calculés dans la fenêtre courante. Une traduction sans masque ou une taille hors plage utilise le texte système. Les deux hôtes utilisent les mêmes masques Rust. Le tracé GDI garde les avances cumulées du menu pour les caractères pris en charge.

Le format `RTP3` conserve le masque de référence et les corrections `RTP2`. Il ajoute les corps utilisés aux largeurs 960, 1280 et 1920 en densité simple et double, avec quatre phases horizontales au quart de pixel. À taille correspondante le jeu applique la couverture native. Le filtre continu sert aux tailles intermédiaires et aux anciens fichiers `RTP2`.

Le dessin du verre est assuré par `ferro_arcade::verre`. L’hôte transmet un rectangle en pixels physiques, les couleurs sRGB et les paramètres du bouton par appel. La teinte verticale est calculée une fois par rangée, le reflet oblique et la couverture de la tranche restent évalués au centre de chaque pixel. La sélection, le focus et le calcul des zones de clic restent dans l’hôte. Le paquet Mac conserve sa composition CoreText et élimine les données propres à Windows lors de l’édition de liens.

Les rectangles, capsules, cercles, contours et segments utilisent la même toile Rust dans `ferro_arcade::toile`. Le segment conserve les extrémités rondes et limite la couverture des traits fins à leur largeur. La découpe par rangée évite de visiter tout le rectangle d’une longue diagonale. Le verre, les tracés et les libellés de pause partagent le contrôle des dimensions et la composition BGRA prémultipliée. L’hôte garde les transformations de coordonnées et le traitement des glyphes système.

Le filtre commun de Ferro calcule une fois les limites de chaque colonne du masque. Les cases intérieures ont une largeur entière. Le calcul conserve l’ordre des additions pour que les couvertures à mi-teinte gardent le même arrondi. Le dessin prépare les 256 niveaux d’encre une fois par libellé.

Après une modification des libellés, sur un Mac avec le jeu déjà construit, depuis `source/ferro`, régénérer les masques avec la commande suivante. Le premier chemin désigne le dossier de construction contenant `obj` et `semis`.

```sh
bash windows/tester-hote.sh "$DOSSIER_MAC" --imprimer-pause "$DOSSIER_MAC/pause.bin"
cmp "$DOSSIER_MAC/pause.bin" essai/semis/src/pause/libelles.bin
bash windows/tester-hote.sh "$DOSSIER_MAC" --imprimer-aventure "$DOSSIER_MAC/aventure.bin"
cmp "$DOSSIER_MAC/aventure.bin" essai/semis/src/pause/aventure.bin
```

En cas de différence attendue, remplacer le masque correspondant dans `essai/semis/src/pause/` par le résultat et recompiler. Vérifier les marges, le centrage, les clics et les trois langues. Le numéro de révision de la toile permet à Direct3D de conserver la texture lorsque son contenu est inchangé. Le redimensionnement de la cible invalide cette révision.

Pour préparer les programmes avant distribution, utiliser le préparateur Rust de Ferro sur Windows. Depuis le dossier source/ferro, indiquer le chemin absolu du dossier HLSL produit par la construction. Le compilateur graphique fourni par Windows reste nécessaire.

```powershell
$hlsl = 'C:\trip-pc\ressources\HLSL'
$liste = Join-Path $hlsl 'liste.txt'
py -3 windows/nuanceurs/preparer.py $hlsl --liste-native $liste
if ($LASTEXITCODE) {throw 'Liste incomplète'}
$projet = (Resolve-Path ../../ferro-rust/Cargo.toml).Path
Push-Location $hlsl
try {
    cargo run --locked --release --manifest-path $projet -p ferro-rendu --example preparer -- $liste
    if ($LASTEXITCODE) {throw 'Programmes incomplets'}
} finally {
    Pop-Location
}
py -3 windows/nuanceurs/preparer.py $hlsl --verifier
```

Avec un exécutable déjà compilé, ouvrir le dossier HLSL puis appeler `preparer.exe liste.txt`. Le préparateur lit les chemins relatifs depuis le répertoire courant.

Le jeu utilise en priorité les programmes du sous-dossier `Prepares` qui correspondent au code HLSL et aux réglages de la scène. Si un programme manque ou si le contrôle échoue, le jeu consulte `%LOCALAPPDATA%\Mindball\CacheDX`, puis compile localement si nécessaire. Cette compilation peut prendre plusieurs minutes. Définir `TRIP_TRACE_DX=2` pour relever dans `Mindball-DX.log` la provenance des programmes et le temps du premier rendu. `TRIP_CACHE_DX=0` désactive les deux caches.

Pour capturer le titre hors écran, lancez « Mindball.exe --titre dossier 2560 1440 ». Le programme produit dossier/titre.png sans charger votre profil. Utilisez 720 1280 pour vérifier la disposition verticale.

## Verrière

Ferro calcule le maillage, la pose des ferrures et les masques de réfraction en Rust. Sur Windows, il compose également le fond statique avant les commandes du HUD. Le calque comporte les orientations paysage et portrait, avec verre opaque ou transparent. Le centre reste vide. La scène 3D et les instruments sont rendus séparément.

Après une modification du fond dans Menu.mm, reconstruire le jeu sur Mac et régénérer le calque depuis source/ferro.

```sh
bash windows/interface/calque.sh /tmp/trip-mac /tmp/verriere.bin
cmp /tmp/verriere.bin ../../ferro-rust/arcade/src/cockpit/verriere.bin
```
