# Ricochey · FERRO

**Un vaisseau éteint. Chaque ricochet le rallume.**

Ricochey est un jeu d’arcade 3D natif : renvoie une bille chromée, lis les
ouvertures du couloir et remets les systèmes du vaisseau sous tension.
Inspiré de *The Light Corridor* (Amiga) et de l’arcade des années 80, avec
ses propres visuels, niveaux, sons et musiques.

[Télécharger Ricochey](https://github.com/M4D135/ricochey-pack/releases)

## Deux façons de jouer

- **Voyage Prisme** : 160 sections, sept chapitres et trois boss. Effacement,
  Résonance, Essaim, Observatoire, Déphaseur, Vortex et Horizon s’enchaînent
  sans retour au titre. Azur et Ambre changent le passage et l’arrangement
  musical. Le tracé fait 18 km, soit environ une heure à vitesse normale
  sans boost ni arrêt ; une partie réelle peut durer plus longtemps.
- **Infini** : une nouvelle graine et un nouveau parcours à chaque départ,
  avec variations de couleurs, matières, formes, ouvertures et obstacles.
  Le pont de départ ne propose plus les anciens menus d’épisodes.

Les bonus plient la lumière des murs et peuvent déformer le son. Le mode
**Confort** désactive les distorsions. La physique ne dépend ni du fondu
ni des effets : un mur plein bloque le vaisseau, et une bille collée doit
être relancée avant d’avancer.

## Jouer sur Mac

macOS 15 ou ultérieur, Mac Apple Silicon. Décompresser le ZIP Mac, déplacer
Ricochey dans Applications et lancer le jeu. Préversion non notariée.
**U** au titre, ou **Options → Mise à jour**, vérifie les versions disponibles.

- Souris ou manette : viser.
- Clic gauche, **Q** ou **Espace** : relancer / avancer.
- Clic droit ou **S** : boost. **Échap** : pause.

Le port Windows x64 est suivi sur la [branche Windows](https://github.com/M4D135/ricochey-pack/tree/codex/ricochey-ferro-windows).
Ne pas confondre une compilation avec une qualification sur GPU matériel.

## Construire

La version maintenue est **FERRO**, avec un rendu Metal sur Mac et un
port Direct3D sur Windows. Aucun éditeur Unreal n’est nécessaire.

    bash source/ferro/construire.sh /tmp/ricochey
    bash source/ferro/tester.sh

Voir [les contrôles et les notes Mac](source/ferro/MAC.md), [le modèle Infini](source/ferro/INFINI.md)
et [la conception du Voyage](docs/design/ARCADE-PRISME.md).
Les anciennes variantes ne sont plus maintenues ; leur historique Git est conservé.
