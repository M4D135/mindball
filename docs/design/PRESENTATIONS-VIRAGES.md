# Virages sur Mac · mesure affichée du parcours

Recette du 20 décembre 2026 réservée au candidat local instrumenté. La version publique et l’application installée n’intègrent pas cette option.

## Préparer l’essai

1. Extraire le kit sans déplacer l’app dans Applications. Utiliser un Mac déverrouillé et libre, sans partie. Noter modèle du Mac, écran, résolution, fréquence fixe ou variable, alimentation et mode économie. Garder ces paramètres pendant les huit passages. Éviter l’extinction de l’écran et les fenêtres superposées pendant environ trois minutes.
2. À la racine du kit, utiliser un dossier de journaux neuf. Après invocation volontaire, ne plus toucher au Mac pendant les 20 secondes de préparation puis pendant les huit passages. Le script vérifie l’identifiant du candidat, la signature locale, le verrouillage, l’inactivité et l’absence d’autre instance. À la reprise du clavier ou de la souris, au verrouillage, à l’apparition d’une autre partie ou après 65 secondes pour une passe, il interrompt uniquement le processus lancé par la recette.

```sh
python3 MesureViragesMac.py --lancer ./Ricochey.app --dossier mesure-ecran
```

3. Le mode accessoire ouvre une fenêtre de 640 × 414 points sans demander le focus clavier. Relever les dimensions réelles en pixels dans les lignes METAL. Le jeu choisit les commandes du témoin, sans injection sur le bureau, sans profil ni lecture bloquante de texture. Le test de manette et d’audio reste indépendant. L’analyse se relit hors ligne avec les commandes suivantes.

```sh
python3 MesureViragesMac.py --relire --dossier mesure-ecran
for fichier in mesure-ecran/*.log; do
  python3 ComparerRaccord.py reference-hors-ecran.log "$fichier" || exit 1
done
```

## Lire le résultat

Avant chaque parcours, la fenêtre attend le signal de visibilité d’AppKit. Une surface neutre est ensuite présentée jusqu’au premier horodatage Metal positif. Toutes les tentatives figurent dans les lignes AMORCE. Cette étape précède la création du parcours et les deux images mesurées du titre. Le temps de démarrage de l’application reste distinct des intervalles affichés.

Chaque passage rejoue le même parcours dans un processus neuf. A désactive le cache et B le conserve. Utiliser l’ordre A1 B1 B2 A2 B3 A3 A4 B4. Chaque condition commence deux paires et occupe le même rang moyen. Le lecteur contrôle ordre.txt et les instants de début et de fin. Les anciens journaux partiels sont conservés séparément. Les huit passages doivent avoir la même résolution et les mêmes 2 018 lignes TRACE. Les 1 013 notifications Metal attendues par passage couvrent deux images du pont, 1 010 images du parcours et le retour au pont. Les deux demi-images du vol correspondent au raté et à l’arrivée. Aucune notification absente, nulle ou dans le désordre n’est acceptée. Les rendez-vous sans drawable et les files pleines sont comptés à part. En cas d’interruption ou d’occultation, conserver les journaux et refaire une série complète dans un autre dossier.

Les intervalles viennent de presentedTime, dans l’ordre des images soumises. Le premier relie le pont à l’entrée et le 262e couvre la reprise. Le délai du début du traitement à la présentation est indiqué séparément. Conserver les valeurs brutes, la médiane, les p95 et p99, le maximum et le décompte strictement supérieur à 1/60 s sur 4 040 intervalles affichés par condition. La fréquence variable et la gigue autour du seuil peuvent influer sur ce décompte. Ce parcours inclut le coût du témoin et avance de deux pas par image, sauf au raté et à l’arrivée. Une partie interactive avec manette et son constitue un autre essai.

## Ce que les mesures précédentes établissent

Sur les mesures hors écran, le cache réduit les pics d’entrée et de reprise. Les dépassements de 1/60 s augmentent de 30 à 40 sur Metal et de 42 à 52 sur WARP pour 3 030 images par condition. Aucun gain global de fluidité n’est établi. Le nouveau chemin Windows DXGI est distinct de ces comparaisons WARP avec lecture CPU.
