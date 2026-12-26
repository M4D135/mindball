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

## Traverser le couloir

Dans la 0.2.2, la boule traverse les ouvertures jusqu’au prochain obstacle. Le couloir accélère sur les tirs longs. Trois ouvertures franchies d’affilée libèrent une trouvaille. Au retour, la boule peut briser les briques par derrière. Dans une arène, un tir qui dépasse toutes les cibles laisse la place à la boule suivante ou à un nouveau service gratuit.

Chaque lieu a sa propre phrase musicale. Les basses animent le cadre sans déplacer la surface de frappe. Le mode Confort garde le cadre immobile.

## Tenir jusqu'à l'aube

Une partie est une nuit : elle commence à 22 h et finit à 6 h. Un trip fini vaut une heure, et chacun emmène ailleurs.
Laisser passer la boule fait reculer le trip ; à force, tout s'éteint et il faut un souffle pour repartir. On en a trois.
Quand il n'en reste plus, il retombe ; à 6 h, il se réveille au petit jour. Si un trip traîne, chaque renvoi compte davantage.
Chaque nuit gagnée rend la suivante plus dure.

| Monde | Ses lieux |
| --- | --- |
| **Prisme** | Le cristal, le récif, la forêt aux champignons, les fleurs de néon. |
| **Dub** | Le moment calme : la plage, les montagnes bleues, la rue de Kingston, la cabane. |
| **Enfer** | Le mauvais voyage : la chair, la messe noire, l'asile. |

- **Le trip monte** à force de bien renvoyer, puis s'envole : un vol au-dessus du lieu, où l'on choisit le trip suivant.
- **Un gardien** attend à la fin de presque chaque trip : un chat qui n'a plus que son sourire, un hamburger affamé, un mur
  d'enceintes, un médecin de peste… Le battre donne à choisir entre deux charmes, gardés toute la nuit. S'il gagne, il part
  avec un souffle, jamais le dernier.
- **Les trouvailles** flottent dans le couloir : boule géante, trois boules, feu, filet, ralenti, gravité, pluie d'éclats… Les
  éclats ramassés rachètent un souffle.
- **Un jeton** ouvre parfois une salle d'arcade : casse-briques, flipper, barils, envahisseurs, labyrinthe, plateformes,
  boucles, ping-pong.
- **Six clins d'œil** sont cachés dans la nuit.
- **Le carnet** garde tout ce qu'on a trouvé, soixante-quatre choses en tout. Il s'ouvre depuis la pause ou la fin de la nuit.
- Renvoyer **en plein cœur** de la vitre rapporte davantage, et cinq fois de suite, la boule s'enflamme.

L'image suit la musique, écrite pour le jeu et jouée par son propre synthétiseur. Les lieux, les personnages et les apparitions
sont calculés par la carte graphique, sans vidéo ni image toute faite.

## Jouer

Windows x64 en test. Décompresser le dossier complet, laisser le répertoire `ressources` à côté de `Trip.exe` et lancer l’exécutable. L’hôte utilise Direct3D 11. Le [guide Windows](source/ferro/windows/README.md) décrit les contrôles, la compilation et la comparaison des rendus.

Mac Apple Silicon, macOS 15 ou ultérieur. Préversion signée localement, non notariée par Apple : au premier lancement, macOS la
refuse. Ouvrir alors Réglages Système, Confidentialité et sécurité, puis choisir « Ouvrir quand même ».

- Souris, clavier ou manette : diriger la vitre et renvoyer la boule.
- Clic gauche, **Q** ou **Espace** : lancer la boule ; garder appuyé, on fonce.
- **Échap** : pause. Le mode **Confort** s'y règle : moins d'éclairs et de mouvement, scènes sombres adoucies.
- Un clic, **Espace** ou **A** à la manette passe l'ouverture. **R** : recommencer.
- Au premier lancement, un écran d'avertissement propose de jouer tel quel ou en Confort. Il se relit depuis la pause.

Le jeu n'envoie rien sur Internet. Sur Mac, il garde sur l'ordinateur un journal technique des cinquante dernières séances, le record et
le carnet, dans `~/Bibliothèque/Application Support/Ricochey Trip`, que l'on peut effacer.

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
