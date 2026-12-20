# Voyage en courbe et portes stables · 20 décembre 2026

**Candidat de développement.** Le menu Voyage mène au vrai parcours avec un profil temporaire distinct sous `Ricochey-Voyage-Local`. Sur Windows, la touche 1 ouvre Voyage. L’entrée Virages reste le banc séparé. Les paquets publics 0.1.9 et l’application installée restent en place. Le contrôle des empreintes avant et après sur Mac couvre le profil, le binaire installé et son Info.plist.

Au moment du contrôle, `/Applications/Ricochey.app` indique 0.1.4, build 49. Le code de cette version adapte déjà le point de vue aux obstacles. La mesure chiffrée ci-dessous porte sur le suivi de la branche avant correction. L’application de test Mac se distingue par l’identifiant `fr.estrasse.ricochey.voyage.local`, même si elle hérite de la mention 0.1.9 build 54.

## Ce qui change dans la campagne

Après Effacement 6, la section 2 sur 160 (épisode 1, stage 01) offre une portion libre entre les portes `l01_g01` et `l01_g02`. Le trajet y suit deux arcs horizontaux tangents de 8 m, vers la droite puis en sens inverse, de 41,578 à 57,578 m. Le cap maximal atteint 9,55°. Les portes gardent leurs plans droits. Le code vérifie les identifiants et l’espace libre. Aucune section ni distance n’est ajoutée.

La simulation à 120 Hz avance la bille en XYZ monde et recalcule sa position par rapport au tunnel. Dans toute la section 2, la composante latérale utilise le coefficient nominal 0,63, sans effet de rotation ni perturbation aléatoire périodique. Les tirages sont conservés. Les rebonds du jeu, dont le retour à la limite de profondeur, restent actifs. Ce choix modifie le score de la trajectoire témoin après la courbe. Les autres sections ne reçoivent pas ce modèle de vol. Les quatre sens et le raccord avec un ascenseur dynamique restent à intégrer à la campagne.

L’ancienne vue se décalait vers l’ouverture et la focale liée au turbo pouvait faire reculer l’œil de 264,805 cm en un pas (section 8). En Voyage, la vue suit désormais l’axe du couloir à distance et focale constantes. La porte s’estompe derrière la raquette après franchissement. La rotation progressive dans la courbe est voulue. La correction de cadrage ne vise ni Infini ni la démo.

## Arrêt apparent sur PC

Dans la version publique, à zéro vie, le jeu cesse normalement de simuler et indique FIN dans la barre de titre. **R** reprend la partie au dernier sas et **T** revient au titre. Le candidat Windows l’indique au centre de l’écran et propose aussi A et Y à la manette. Le test garde la fin stable pendant 120 appels, puis contrôle la relecture disque et le retour au titre.

Autre défaut reproduit en section 38, dans le volume de la caisse mobile `l36_o01`. Le service pouvait partir avec le centre de la bille libre et son bord dans la caisse. La même série de 98 306 commandes fait perdre huit vies avant et une après. Le test réduit attend vingt pas puis déplace la raquette et vérifie le service à sept vies. La vérification du volume s’applique aux obstacles mobiles du Voyage à l’instant du service. Les chocs après relance restent possibles, notamment à la pyramide de la section 49. Le jeu invite à déplacer la raquette si le service attend.

Le gel signalé sur PC n’a pas été reproduit avec certitude. Le journal Windows consulté ne contenait pas d’erreur ou blocage Ricochey correspondant. La sonde précédente sur le PC physique a identifié Intel Graphics 8086:B090 en classique et en Virages, Microsoft 1414:008C pour WARP. Ses douze contrôles hors écran concernent l’ancien candidat. Le PC n’était plus joignable pour la nouvelle endurance. Aucune conclusion sur la présentation, la manette physique ou la sortie audio de cette version.

## Résultats communs

- Les tests de caméra passent aux portes `l01_g03` et `l07_g02`, en paysage et portrait, avec et sans turbo, avec et sans Confort. Les 16 traces donnent zéro déplacement transversal par rapport à l’axe et zéro recul. Contrôle de la focale et des faces du sas, et vérification de l’espace de fondu sur les 1 204 portes.
- Entre contacts, 2 185 pas libres dont 637 dans la courbe et huit franchissements de tangente. Écart maximal par pas de 0,000128352 cm en position et 0,000065796 cm/s en vitesse. Bille collée à trois emplacements de la courbe avec turbo et visée forcée pendant 120 pas chacun, sans avance ni validation. Le vrai bonus Colle est aussi éprouvé contre un montant pendant 260 pas par format.
- Les fichiers témoins V1 et V2 restent identiques. Avec la graine V3 `0x5ba9df300001`, le sas 2 est le même que sur le tracé droit, à 214 points, cinq vies et 2 215 pas. Après rechargement, cinq ratés volontaires conduisent à la défaite au pas 3 649. Le fichier reste identique après défaite et reprise. Au sas 3, cinq vies et 532 points au pas 4 434, contre 504 points sur le tracé droit. Les quatre fichiers témoins sont identiques entre Mac et Windows.
- Empreinte SHA-256 du sas 2 avant, après défaite et à la reprise `1be95ddfeb2e954c3d683162d59588e765be0339d536363715a673a214c68864`. Sas 3 après passage `bf03471899d1628c3d936242bf3b9472b8d53f83a7682a84048fcc613bddb1bc`.

## Mac · 03460bd

Le Voyage conserve 160 sections, sept chapitres, trois boss et 18 km, soit **60 min à 5 m/s** hors arrêts et turbo. Les deux simulations CPU du Voyage atteignent HORIZON. Paysage en 3 738,96 s avec 15 pertes et portrait en 3 919,77 s avec 13 pertes. Les relectures sans pilote reproduisent les empreintes `7619305bf6df21d4` et `996d82bb77a24962`, sans segment entrant opaque détecté.

Le vrai client Metal hors écran parcourt le menu, Effacement 6 puis la section 2 sans rechargement intermédiaire. Défaite provoquée au pas 3 558, action Rejouer, entrée, milieu, sortie du virage, sas 3 puis retour au titre. 735 images. Le fichier du sas 3 est identique à celui de la recette disque. Le contrôle du vertex Metal avec fragment témoin sur M5 donne au plus 0,45 pixel par axe sur 120 points. Le binaire ordinaire et le candidat passent la vérification locale de signature ad hoc.

Pour refaire le contrôle du vrai client Mac depuis la racine du dépôt, avec l’arborescence temporaire du test et sans fenêtre visible, utiliser les commandes suivantes.

```bash
set -eu
d=$(mktemp -d /tmp/ricochey-profil-ui.XXXXXX)
mkdir "$d/prises"
RICOCHEY_VOYAGE_VIRAGE=1 bash source/ferro/construire.sh "$d/build"
RICOCHEY_QA_HORS_ECRAN=oui RICOCHEY_QA_CAMPAGNE=oui \
  RICOCHEY_QA_PROFIL="$d/Profil.plist" RICOCHEY_CAPTURES="$d/prises" \
  "$d/build/Ricochey.app/Contents/MacOS/Ricochey" --essai
```

## Windows · a50719e

[CI Windows 50599998900](https://github.com/M4D135/ricochey-pack/actions/runs/50599998900) sous MSVC x64. 13/13 contrôles du candidat et 6/6 sans options de développement. Le client Win32 en fenêtre cachée reçoit des messages de souris et de clavier. Le premier sas enregistré est celui de la section 2 au pas 2 215. La défaite voulue arrive au pas 3 558 à 5 595,83 cm, comme sur Metal. La touche R ramène les cinq vies au sas 2 et le sas 3 est rejoint au pas 4 434 avec cinq vies. Les poses d’entrée, de milieu et de sortie utilisent le shader du jeu.

L’endurance ajoute 108 000 pas après le redémarrage, soit 15 min simulées. Sur l’ensemble du test, 111 559 pas, 456 rendus sur texture WARP, 31 changements de section et 28 reprises, au plus quatre échecs successifs au même sas. Retour au titre par T. La durée réelle du test accéléré est de 34,4 s pour la boucle mesurée. Le rendu avec relecture a pris jusqu’à 575 ms sur la VM. Le mixage PCM est contrôlé en mémoire, sans périphérique audio. Il n’y a aucun appel de présentation et aucune mesure de cadence affichée.

Le [premier essai à résolution réduite](https://github.com/M4D135/ricochey-pack/actions/runs/50599603554) répétait le même raté dans la section 12 en pilotant la visée à 320 × 207. La simulation avançait et les reprises aboutissaient. L’essai final conserve la grille de visée 1 280 × 828 entre les rendus réduits et varie légèrement la visée après deux échecs. Cette modification porte uniquement sur les commandes synthétiques de la recette.

Pour reproduire depuis la racine Windows, choisir un répertoire de compilation neuf.

```powershell
cmake -S source/ferro/windows -B vol -A x64 -DRICOCHEY_VIRAGES_LOCAL=ON -DRICOCHEY_VOYAGE_VIRAGE=ON
cmake --build vol --config Release --parallel 3
ctest --test-dir vol -C Release -V --output-on-failure
```

Le dossier Windows local contient l’exécutable et le shader du dernier passage CI. Les 54 autres ressources viennent du candidat DXGI vérifié, avec contrôle SHA-256 de chaque fichier. Le dossier assemblé reste à essayer en session interactive sur PC.

## Contrôles ouverts avant diffusion

1. Sur le PC physique, essayer le candidat dans Voyage. En cas de gel, relever la section, les vies et si R ou T répond. Si la fenêtre ne répond plus, conserver l’heure, le journal d’application et le diagnostic graphique. Distinguer la fin de partie, un service en attente et une fenêtre réellement bloquée.
2. Sur les deux écrans, passer les portes en Confort et en turbo, puis contrôler la reprise après fermeture. Mesurer les images effectivement présentées. Vérifier à la manette le service, la prise, la pause et le retour. Écouter les impacts, la pause et le mode muet.
3. Garder les essais utilisateurs et les profils isolés jusqu’à la validation. La signature Developer ID, la notarisation et les tests des paquets de distribution sont des étapes distinctes. Aucun de ces résultats n’autorise une diffusion publique.
