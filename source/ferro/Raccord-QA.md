# Raccord de l’ascenseur • 20 décembre 2026

Ce banc volontaire reprend le parcours a3fb668 et les messages Win32
de 93c4a4ca. Il utilise le moteur C++ existant. La branche de qualification
est isolée de la 0.1.9 et du lot satin. Aucun profil du joueur n'est chargé.
La construction Mac standard exclut le défi et le projet CMake séparé
n'ajoute aucune cible au produit Windows.

## Scénario commun

1. Depuis le pont, servir sans avancer, puis décentrer la raquette.
   Une seule sortie au pas 521. Une commande neutre ne redémarre rien.
   R remet le défi à son origine avec une bille tenue. Une deuxième
   demande est rejetée. Aucun fichier de sauvegarde n'intervient.
2. Servir en avançant. La première porte fixe est remplacée par
   l'ascenseur vertical du secteur Infini 3, graine 0x47731, centré sur
   la couture de 900 cm. Son épaisseur couvre les deux côtés du virage.
   Le rendu et la collision prennent le même contour mobile à l'heure
   du défi. La raquette et la coque traversent une fois le dos du sas.
   Après dégagement de la coque, les commandes de parcours reprennent.
   La bille garde le balayage du sas mobile pour les retours.
3. Tourner à gauche puis monter. Les quatre sas fixes restants sont
   franchis. Arrivée au pas 1497, arc 6000,487665 cm. Trois services
   et trois prises sur cette deuxième tentative. Sur les deux tentatives,
   1911 pas libres gardent une vitesse XYZ constante et une position
   égale à la précédente plus la vitesse multipliée par 1/120 s, à
   moins de 1e-8 cm. Chaque intervalle de mouvement de la coque et de
   la raquette est vérifié contre les triangles fixes et le sas mobile.

Le premier écart de commande potentiel est la grille de visée. Le pilote
initial peut demander Y=0,85. Win32 dispose ici de 207 pixels entre le
centre et le haut. Le deuxième ordre du raté utilise donc sur les deux
plateformes le pixel (560,31), soit Y=176/207. La visée est quantifiée
avant l'envoi aux adaptateurs. Les tests n'arrondissent jamais la bille.

## Rejouer depuis source/ferro

Sur Mac, lancer uniquement la construction QA créée par ces commandes.
Le mode raccord exige le hors-écran. Il dessine huit poses, dont le
raté, le retour au pont, la traversée et la dernière prise suivie de
l'arrivée. AppKit traite des événements locaux de souris et de clavier.

```sh
sortie=$(mktemp -d)
mkdir "$sortie/images"
RICOCHEY_QA=1 bash construire.sh "$sortie"
RICOCHEY_QA_HORS_ECRAN=oui RICOCHEY_QA_DEFI_VOLUME=raccord \
RICOCHEY_CAPTURES="$sortie/images" \
  "$sortie/Ricochey.app/Contents/MacOS/Ricochey" --essai > "$sortie/metal.log"
```

Windows utilise une fenêtre de messages sans focus et Direct3D 11 WARP.
La cible dédiée est dérivée du banc Windows original et ne lie aucun
exécutable public. Le premier passage de CTest vérifie les bancs isolés
et le parcours. Le suivant exporte les positions pour la comparaison.

```powershell
cmake -S windows/virages -B build -A x64 -DRICOCHEY_VIRAGES_CPU_QA=ON -DRICOCHEY_VIRAGES_WARP_QA=ON
cmake --build build --config Release --target ControlesViragesCPU ControleViragesWARP --parallel 3
ctest --test-dir build -C Release --output-on-failure
./build/Release/ControleViragesWARP.exe raccord > win.log
python tests/ComparerRaccord.py metal.log win.log
```

Copier metal.log depuis le Mac avant la dernière commande. Utiliser
PowerShell 7 pour la redirection UTF-8. La CI génère sa référence sur
un runner Mac CPU. Le test local a comparé le vrai rendu Metal au même
banc CPU, sans différence sur les 2018 lignes. Une faute volontaire
d'un pixel à l'ordre 617 déclenche un rejet au bon pas.

## Résultats croisés

[CI 50556201883](https://github.com/M4D135/ricochey-pack/actions/runs/50556201883),
source ca05aa9, 17/17 tests Windows réussis. Les traces Win32 WARP
téléchargées ont aussi été comparées directement à celles du Mac Metal.
Deux passages Metal produisent huit PNG identiques entre les passages.
Les huit captures WARP comprennent un témoin de présence du sas par
différence avec le rendu sans ascenseur, mesurée avant ajout de la bille.
Aux pas 96 et 144 de la reprise, le sas change 137 867 et 36 480 pixels.

- Premier écart numérique au pas 224 du raté. Le centre Y du contour vaut
  −26,534801483154297 cm sur Mac et −26,53480339050293 cm sur Windows.
  Trente et un pas diffèrent sur ce champ, avec un maximum de 3,815e-6 cm.
- Seule différence de position de la bille à l'ordre 896, pas 375 de la
  reprise. La bille est alors tenue sur la raquette. L'écart X vaut
  1,422e-14 cm au plus. Aucun écart de position en vol libre.
- Aucune différence sur la visée en pixels, l'avance, l'action, les
  masques d'événements, l'état tenu, l'arc, la raquette locale ou la
  vitesse XYZ. La comparaison vérifie le masque des contacts par pas,
  sans comparer chaque normale ni l'instant interne de chaque choc.
  Les seuils de rejet sont 1e-4 cm pour l'ascenseur, 1e-5 pour les autres
  valeurs continues et zéro pour les champs discrets.

## Portée

Il s'agit d'un passage à phase ouverte avec pilotage synthétique. La
fermeture, le pincement et les chocs mobiles restent des recettes
distinctes. Les quatorze contrôles Metal antérieurs passent encore,
dont prise et raté dans quatre directions, fermeture et perte de coque.
Le redépart est local à cette tentative. Il reste à qualifier la reprise
persistante, les commandes humaines et la cadence sur matériel, les
matériaux du jeu Windows, les enchaînements de plusieurs ascenseurs et
l'intégration aux modes Voyage et Infini avec bonus. Aucune activation
publique ne découle de ce résultat.
