# Ricochey FERRO / Metal, premier prototype Mac

Base : branche codex/ricochey-ferro-macos, commit 83d2023191ccb1f272193f7628657abb92f0e40b.
Référence de jeu : Unreal, pas Godot. Le README Unreal distingue Shipping 150
et Development v21. Les captures natives v21 ne sont pas présentes dans ce checkout ;
aucune parité visuelle ou sonore n’est revendiquée.

## Compiler et jouer
Depuis source/ferro : `./construire.sh /chemin/de/sortie` (Xcode, Python 3, Apple Silicon).
Ouvrir Ricochey.app. Entrée ou Jouer démarre l’épisode 1.
Souris : viser ; clic gauche, Q ou Espace : relancer/avancer ; clic droit ou S :
boost ; Échap : pause ; D : orientation. Les menus permettent de couper le son.

## Vérifier
`./tester.sh` exécute les quatre suites de la branche.
`python3 tests/parite.py` compare le comportement à la logique de collision du pawn Unreal,
sans lancer Unreal. Sur le Mac M5 : 6 018 950 pas comparés, sans divergence.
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
