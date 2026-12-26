# Trip

![La vitre et la boule dans le récif.](images/recif.jpg)

> **Avertissement.** Ce jeu contient des éclairs, des mouvements rapides et des scènes sombres (sang, monstres, araignées). Il
> peut provoquer des crises d'épilepsie chez les personnes photosensibles, même sans antécédent. Si vous êtes concerné,
> demandez l'avis d'un médecin avant de jouer. Arrêtez-vous tout de suite en cas de malaise. Le mode Confort atténue les
> effets, il ne protège pas : une vitre agitée très vite peut encore faire clignoter l'image.

Un jeu d’arcade 3D pour Mac et Windows x64, en préversion. Vise les ouvertures, casse les blocs et déplace la vitre pour intercepter le retour. Chaque objet attrapé peut changer le décor et la musique.

**[Télécharger](https://github.com/M4D135/trip/releases)** · [La page du jeu](https://index.estrasse.fr/jeux/ricochey/)

| | |
| --- | --- |
| ![Le couloir sous l'eau, le corail pousse sur les murs.](images/recif.jpg) | ![Une rue en fête, la nuit, entre les enceintes.](images/kingston.jpg) |
| ![Un couloir d'hôpital, un médecin de peste attend au bout.](images/asile.jpg) | ![Un flipper géant dans une salle d'arcade.](images/flipper.jpg) |

## Jouer

Visez les ouvertures et interceptez la boule quand elle revient. Maintenez le bouton de tir pour accélérer. Trois passages réussis de suite font apparaître un bonus. La boule peut aussi casser des briques sur le retour.

Le parcours compte huit étapes. Les onze décors ont chacun leur musique. Un jeton ouvre une salle d’arcade. La pause donne accès au carnet et au mode Confort, qui réduit les effets et immobilise le cadre de la raquette.

| Action | Commande |
| --- | --- |
| Déplacer la raquette | Souris, flèches ou stick |
| Lancer ou accélérer | Clic, Espace ou bouton A |
| Pause | Échap |
| Recommencer | R |

## Installer

**Mac** · Apple Silicon avec macOS 15 ou ultérieur. La préversion est signée localement et sans notarisation Apple.

**Windows x64** · Décompressez le dossier complet et lancez `Trip.exe` en laissant `ressources` à côté. Le [guide Windows](source/ferro/windows/README.md) détaille les essais Direct3D 11 et la comparaison avec le rendu Mac.

Les scores et le carnet restent sur votre ordinateur. Les sauvegardes se trouvent dans `~/Library/Application Support/Ricochey Trip` sur Mac et `%LOCALAPPDATA%\Ricochey Trip` sous Windows.

## Construire

Il faut Xcode, Python 3 et Rust. Aucune autre bibliothèque n'est téléchargée.

```bash
bash source/ferro/essai/trip/construire.sh sortie
```

L'application est créée dans `sortie/Trip.app`.

## Vérifier la physique

Après la compilation sur Mac, depuis la racine du dépôt, ces commandes testent les trajectoires et les collisions sans ouvrir de fenêtre. La dernière simule trois niveaux de jeu avec deux vitesses d’avance.

```bash
export C="$PWD" NOM=controle V="$PWD/travail"
. source/ferro/essai/trip/outils/env.sh
construire
banc banc-libre
banc banc-murs 24 650 1
```

## Où trouver quoi

Le jeu est dans [`source/ferro/essai/trip/`](source/ferro/essai/trip) :

- `JeuTrip.hpp`, `PartieTrip.inl`, `Trip.hpp`, `Nuit.hpp`, `Bonus.hpp`, `Secrets.hpp` : les règles, au pas fixe de 1/120 s.
- `Prisme*.metal`, `Dub*.metal`, `Enfer*.metal`, `Astral.metal`, `Ouverture.metal`, `Perception.metal`, `Voile.metal` : les images.
- `Rencontre.hpp`, `Rencontres.metal`, `rencontres/` : les gardiens et les salles, un fichier de règles et un d'image chacun.
- `Garde.metal`, `Garde.hpp` : le garde-fou contre les éclairs. Là où l'image clignoterait trop, elle laisse une traînée.
- `son/` : la musique et les bruits. `../semis/` : une petite bibliothèque Rust, sans dépendance.
- `tests/` : les règles, jouées par une main simulée. `outils/` : robots joueurs, films, mesure des éclairs ;
  [ECLAIRS.md](ECLAIRS.md) donne les chiffres et leurs limites.
- [MENTIONS.txt](source/ferro/essai/trip/MENTIONS.txt) : les éléments repris d'ailleurs et leurs licences.

Le reste de `source/ferro` est la part du moteur FERRO (C++ et Metal) dont le jeu a besoin. Elle vient de Ricochey, le jeu
d'arcade dont Trip est parti.
