# Ricochey · Virages à la manette et sons du parcours

État du 20 décembre 2026. Les candidats locaux sont construits avec RICOCHEY_VIRAGES_LOCAL. Sources Mac 84f4a12 sur 68545f9 et Windows e184c9b sur 9e3cc8a. Ce relevé actualise les limites des fiches VIRAGES-LOCAL et CADENCE-VIRAGES.

## Jouer sans lancer la recette

Ouvrir Ricochey Virages.app sur Mac ou extraire tout le ZIP Windows avant de lancer Ricochey.exe. Sur le titre, appuyer sur Y à la manette ou V au clavier. Sur Windows, le menu Jouer propose également Virages.

| Action | Manette | Clavier et souris |
| --- | --- | --- |
| Viser | Stick, croix pour les directions franches | Souris |
| Avancer | A ou gâchette droite | Espace |
| Servir, puis maintenir pour attraper | X ou gâchette gauche | Entrée |
| Pause et reprise | Menu / Start | Échap |
| Repartir après une perte | Relâcher puis appuyer sur A | R |
| Retour au titre | Y | T |

X reprend la commande secondaire existante. Elle est indépendante de l’avance pour pouvoir servir à l’arrêt. La visée est absolue. Sur Mac les axes et boutons passent par le routeur GameController, sur Windows par le décodeur XInput. La simulation et les collisions restent celles de Parcours.

Les effets viennent des contacts du parcours. Les sons existants de lancement, paroi, porte, raquette, perte et fin de section passent par le mixeur commun. La pause et le retour au titre purgent les effets du parcours. La musique garde son réglage propre. La recette isole les effets avec la musique à zéro.

En jeu local Mac, les réglages du profil sont lus au démarrage sans ouvrir de destination d’écriture. Le mode Confort ne change plus à l’entrée. Les essais hors écran n’ouvrent aucun profil. Sur Windows, Muet et Confort sont des options de session dans la base existante. Le candidat les conserve et utilise toujours le dépôt temporaire isolé des modes classiques. Il ne crée aucun point de sauvegarde pour Virages.

## Vérifications automatisées

Le scénario ouvre Virages avec Y, sert, suspend le jeu après le premier pas, reprend par Menu, vise, rate, repart avec A, franchit l’ascenseur et les virages, attrape trois fois et revient au titre avec Y. Les deux entrées natives reçoivent des commandes simulées, sans action sur le bureau. Le bouton X est injecté après lecture GameController sur Mac et comme bit XInput sous Windows.

Le test PCM lance le synthétiseur sans appareil audio, isole chaque émission et cherche un échantillon non nul sur son véritable tampon stéréo. Le contrôle du silence utilise le même mixeur. Le second passage active Confort et coupe le son. Le test recoupe le type et le pas de chaque émission avec le journal du parcours. Aucun jugement sur le rendu sonore dans la pièce, la latence de sortie ou la superposition des voix ne peut en être tiré.

Pour reproduire les deux passages, suivre le lancement hors écran de VIRAGES-LOCAL.md en ajoutant RICOCHEY_QA_PAD_SON=1, puis la même commande avec RICOCHEY_QA_PAD_MUET=1 en plus. Utiliser pad.log et muet.log comme journaux. Laisser RICOCHEY_QA_CADENCE absent pour ces deux passages. Depuis la racine, avec les dossiers des journaux décompressés, lancer les contrôles suivants.

```sh
python3 docs/design/VerifierPadSon.py mac-logs windows-logs
python3 source/ferro/tests/ComparerRaccord.py mac-logs/pad.log windows-logs/pad.log
```

Le test chronométré est distinct, sans sonde PCM ni manette injectée. Il garde la fenêtre cachée, sans mesure de présentation.

## À qualifier sur matériel

Manettes physiques et reconnexion, écoute et synchronisation réelles, fréquence affichée et fluidité à la reprise, contrôle humain sur Mac et PC, profil ordinaire après relance. Le PC 192.168.1.99 n’a fait l’objet d’aucune nouvelle tentative SSH pendant ce lot. Windows utilise encore WARP et les matériaux de diagnostic. La signature ad hoc Mac reste réservée au développement. Developer ID et notarisation restent à faire. Les téléchargements publics et le jeu installé restent en place.

## Résultats du lot

- Mac Metal, application locale vérifiée après copie. Le cycle complet passe au clavier et à la manette. Les 2 018 pas sont identiques à ceux du précédent candidat. Au retour au titre, 203 pixels sur 1 059 840 diffèrent dans la zone supérieure de l’aperçu, dans le rectangle x 589 à 628 et y 103 à 110. La zone des boutons est identique.
- Le clavier classique passe, ainsi que la manette simulée en 440 × 680 et 1 100 × 690. Le contenu de la compilation Mac ordinaire est identique à celui de b7a946b reconstruit.
- [Windows MSVC et Direct3D WARP](https://github.com/M4D135/ricochey-pack/actions/runs/50558217395). Recettes locales clavier, manette avec son, manette avec Confort et son coupé, cadence indépendante.
- Les deux journaux confirment les mêmes 27 émissions aux mêmes pas. Quatre services, dix-huit impacts, trois prises, une perte et une arrivée. Tests de silence réussis en pause, au retour au titre et sur les 27 événements du parcours muet. Commandes et contacts identiques entre plateformes. Premier écart numérique au pas 224 sur la hauteur de l’ascenseur, maximum 0,000003815 cm sur le parcours.
- Sous Windows les six tests standard réussissent, dont 25 contrôles XInput simulés. Les images du titre avant et après sont identiques.
- En chronométrage séparé sur 1 010 images, une image Metal dépasse 16,67 ms (maximum 40,424 ms), treize sous WARP (maximum 52,629 ms). Les temps restent sensibles à la charge de l’hôte. Les résultats ne garantissent pas une fréquence affichée de 60 images/s.
