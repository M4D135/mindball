# Ricochey · FERRO

Ricochey est un jeu d’arcade 3D natif : renvoie une bille chromée, lis les
ouvertures du couloir et remets les systèmes du vaisseau sous tension.
Inspiré de *The Light Corridor* (Amiga) et de l’arcade des années 80, avec
ses propres visuels, niveaux, sons et musiques.

[Fiche Ricochey et téléchargements](https://index.estrasse.fr/jeux/ricochey/#versions)

## Ricochey Trip

Une variante à part, sur Mac : chaque objet attrapé emmène dans un autre monde, au rythme de la
musique. [Présentation, commandes et avertissement](source/ferro/essai/trip/README.md).

## Deux façons de jouer

- **Voyage Prisme** : 160 sections, sept chapitres et trois boss. Effacement,
  Résonance, Essaim, Observatoire, Déphaseur, Vortex et Horizon s’enchaînent
  sans retour au titre. Azur et Ambre changent le passage et l’arrangement
  musical. Le tracé fait 18 km, soit environ une heure à vitesse normale
  sans boost ni arrêt. Un rejeu complet sans boost a duré 63 min 02 avec
  les trois boss ; ce n’est pas un temps imposé au joueur.
- **Infini** : une nouvelle graine et un nouveau parcours à chaque départ,
  avec variations de couleurs, matières, formes, ouvertures et obstacles.
  Le pont de départ ne propose plus les anciens menus d’épisodes.

Les visions des seize bonus durent plus longtemps et animent aussi les
faces des obstacles et des sas. Certains bonus déforment le son. Le mode
**Confort** désactive les distorsions. La physique ne dépend ni du fondu
ni des effets : un mur plein bloque le vaisseau, et une bille collée doit
être relancée avant d’avancer.

## Jouer sur Mac

macOS 15 ou ultérieur, Mac Apple Silicon. Décompresser le ZIP Mac, déplacer
Ricochey dans Applications et lancer le jeu. Préversion non notariée.
**U** au titre, ou **Options → Mise à jour**, vérifie les versions disponibles.

- Souris ou manette : viser.
- Clic gauche, **Q** ou **Espace** : relancer / avancer.
- Clic droit ou **S** : boost. **Échap** : pause. **D** : portrait ou paysage.
- Dans Options, **Croisière rapide** est facultative. La Démo reprend
  ce réglage et la difficulté d'Infini.

**Démo** filme trois minutes d'une vraie partie d'Infini, avec des retours
au cockpit pour les impacts et les visions. Elle n'ajoute pas d'obstacles
ou de bonus et ne modifie ni le score du joueur ni ses sauvegardes. Les
plans extérieurs n'apparaissent pas en portrait ni en mode Confort.

Le port Windows x64 est suivi sur la [branche Windows](https://github.com/M4D135/ricochey-pack/tree/codex/ricochey-ferro-windows).
Ne pas confondre une compilation avec une qualification sur GPU matériel.

## État de la version

Cette branche suit le jeu Mac natif en développement. Le numéro de build
affiché au titre identifie le programme lancé ; il peut être plus récent
que le ZIP public. Les captures de la fiche ne servent pas de numéro de
version du téléchargement. La version Windows doit passer sa propre
qualification avant remplacement de son ZIP.

Le virage à bille libre en coordonnées monde est encore une expérimentation
séparée et n’est pas activé dans Voyage. Les anciens Épisodes sont gardés
pour les tests de compatibilité ; ils ne sont pas accessibles depuis le
menu courant. Ne pas confondre l'essai Metal, le rejeu de simulation, et
la signature de distribution nécessaire à une sortie commerciale.

## Construire

La version maintenue est **FERRO**, avec un rendu Metal sur Mac et un
port Direct3D sur Windows. Aucun éditeur Unreal n’est nécessaire.

    bash source/ferro/construire.sh /tmp/ricochey
    bash source/ferro/tester.sh

Voir [les contrôles et les notes Mac](source/ferro/MAC.md), [le modèle Infini](source/ferro/INFINI.md)
et [la conception du Voyage](docs/design/ARCADE-PRISME.md). Voir aussi les
[critères de qualification de la bêta](docs/design/JALON-BETA.md).
Les anciennes variantes ne sont plus maintenues ; leur historique Git est conservé.
