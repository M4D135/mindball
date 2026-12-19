# Ricochey FERRO — candidat Windows x64

Ce candidat est un hôte Win32/Direct3D 11 du port FERRO après la 0.1.2, et non
l'export de l'ancien projet Godot ni un nouvel emballage du jeu Unreal. Il
réutilise sans conversion la simulation à 120 Hz, les sections, la caméra, le
contour des portes, les 12 maillages source, les capsules, les effets de jeu
et le mixeur à transitions musicales. Le logo multitailles est intégré à
l’exécutable et à la fenêtre. Les portes, obstacles et bonus restent
liés à la simulation. Le fondu utilise une prépasse de profondeur, sans
modifier les collisions. Le vaisseau s’arrête devant une cloison entière,
et la projection utilise la position (x, y, z) de l’œil qui contourne un
obstacle ou rejoint la vraie ouverture. Une bille collée bloque le mouvement. Un choc fait tomber le turbo.
Le mode confort conserve les silhouettes et retire la distorsion appliquée à la matière.

Le premier shader HLSL reproduit la projection, les teintes et le fondu,
mais les textures et masques du Metal, la passe de réflexion et le halo HDR
ne sont pas encore portés. Le menu natif (champ de jeu, score et vies dans la
barre de titre) n'est pas le menu graphique Mac. La sauvegarde Mac, la manette,
la démo d'accueil et le système de mise à jour ne sont pas inclus dans ce
premier candidat Windows. Le son utilise WaveOut à travers le mixeur commun ;
aucune écoute physique n'est encore validée.

## Modes

- **Voyage** (`2`) relie sept chapitres et 160 sections, du sas à la
  sortie, avec trois boss à ouvrir, embranchement Azur/Ambre et motifs
  musicaux associés. 18 km, soit 60 minutes théoriques à 5 m/s, avant
  arrêts et accélérations. On ne retourne pas au titre entre les sections.
- **Infini** (`3`) prépare uniquement le secteur courant et le suivant.
  Une nouvelle partie et `R` génèrent un nouveau parcours ; les secteurs
  ne sont pas un recyclage des épisodes.
- **Épisode 1** (`1`) reste l'itinéraire fixe distinct.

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
  et vérification du premier raccord d’Infini.
- Refaire sans `--warp` et vérifier que le journal dit `materiel` (sans quoi
  le moteur a choisi WARP après indisponibilité du GPU).
- Ouvrir `Ricochey.exe`, jouer avec la souris, clic/Espace/Q pour avancer,
  clic droit/S pour booster, Échap pour mettre en pause. Le menu *Jouer*
  ouvre Épisode 1, Voyage et Infini. C désactive les distorsions ; M coupe
  le jeu sans modifier le volume système. Qualifier focus, taille de fenêtre,
  collision et fondu de près, puis écouter le son et parcourir les sept chapitres.
- Le test hors écran n'atteste ni la fluidité en fenêtre, ni la manette, ni
  le son audible, ni la parité visuelle avec Mac/Unreal.

La compilation croisée ne remplace pas ces essais. Ne pas publier ce
candidat comme une version Windows finalisée.
