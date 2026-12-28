# Les plans de l’ouverture et du matin

Les deux jeux chargent les fichiers de `ressources/Plans` directement. Leur compilation ne nécessite ni Blender ni ses extensions. [ORIGINES.md](ORIGINES.md) indique les auteurs et les licences des modèles.

## Refaire les éclairages

L’atelier utilise le module Python de Blender 5.2.5 (`bpy`), NumPy 2.5.5, SciPy 1.18.1, Pillow 13.0.0 et un compilateur C++20 sur Mac. Les deux sources d’origine de la chambre sont conservées séparément. `importer.py` vérifie leurs empreintes avant traitement. Il faut travailler sur une copie des ressources, car les exports remplacent les cartes correspondantes dans l’arbre source.

Depuis la racine du dépôt, choisir un dossier de travail vide et indiquer dans `CHAMBRE` le dossier des deux sources. Activer l’environnement Python de l’atelier puis exécuter :

```sh
P="$PWD/source/ferro/essai/trip/plateau"
M="$CHAMBRE/Trip-Chambre-II.blend"
mkdir -p travail/atelier
cd travail/atelier
python -B "$P/importer.py" "$CHAMBRE/Trip-Chambre-II-Ferro.zip"
python -B "$P/acteur.py" "$M"
python -B "$P/contacts.py" "$M" --mm 5 --rapport contacts.json
python -B "$P/atlas.py" "$M"
python -B "$P/cuisson.py" --ech 14
python -B "$P/lieux.py" Foret Plage Cercle Bains --ech 16 --observations 32
python -B "$P/appuis.py" > appuis.json
```

Le premier import restitue les fichiers de nuit, la géométrie et les caméras de la chambre. `acteur.py` associe chaque triangle à sa matière et transfère les poses du squelette. `contacts.py` vérifie l’écart entre le jean et les deux bras, mains comprises, sur toute la plage des mouvements du film. `atlas.py` reconstruit la scène de travail `cache/deplie.blend`. Les deux scripts suivants vérifient l’identité de la géométrie avant de cuire les cartes. Les images Cycles peuvent varier selon la machine.

`appuis.py` contrôle l'assise et les deux pieds avec la correction de hauteur de `Plateau.metal`. Une borne sur les triangles exclut toute pénétration du support. Un rayon vertical vérifie un contact à moins de 3 mm sur chaque appui. La vérification bras-jean utilise les deux hauteurs de sol.

Pour cadrer un lieu avant la cuisson, utiliser par exemple `python -B "$P/lieux.py" Bains --apercu --ech 6`. Les deux rendus sont dans `cache/`. Dans le jeu, `--poses` accepte `sortie:0.09+s4,sortie:0.32+s4,matin:0.85+s4` pour comparer le plan large, le visage et le matin. Les indices 0 à 4 désignent la chambre, la forêt, la plage, le cercle et la salle de bains. Le suffixe `+confort` vérifie le cadrage et le fondu adaptés.

## Données partagées par les cartes graphiques

- `.sommets` : triangles sans index, huit flottants 32 bits par sommet, dans l’ordre `x y z u nx ny nz v`. Les axes du jeu sont `X, −Z, Y` depuis Blender. Les distances sont en mètres.
- `.classes` : un octet par triangle. Les vêtements et le corps sont séparés des accessoires de la chambre. Les autres décors partagent les classes 60 à 71 de `Ambiance.metal`.
- `Proche.pose` : 16 octets par sommet. Respiration et sursaut sont codés en trois entiers signés 8 bits aux offsets 0 et 4, par pas de 0,2 et 0,5 mm. Repos : trois entiers signés 16 bits à partir de l’octet 8, par pas de 0,025 mm. Paupières : octets 3, 7 et 14, par pas de 0,2 mm. Les nombres multioctets sont en petit-boutiste.
- Les cartes de lumière et de relief font 2 048 × 2 048 pixels. Les deux projections de détail occupent la même texture, aux lignes 0 et 1 100. Chaque carte `.mm16` contient la profondeur en millimètres, zéro hors des zones utiles. Le test de profondeur écarte les détails cachés quand la caméra se déplace. Les flammes et lucioles sont retirées de la scène avant le calcul de l’éclairage du matin.

`semis/src/film.rs` calcule les poses et la caméra. `Plateau.metal` dessine les maillages et `Ouverture.metal` assure la transition avec le couloir. `windows/nuanceurs/convertir.py` prépare ces mêmes programmes pour Direct3D.
