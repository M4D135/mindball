# Ricochey Trip

> **Avertissement.** Ce jeu contient des éclairs, des mouvements rapides et des scènes sombres (sang, monstres). Il peut
> provoquer des crises d'épilepsie chez les personnes photosensibles, même sans antécédent. Si vous êtes concerné, demandez
> l'avis d'un médecin avant de jouer. Arrêtez-vous tout de suite en cas de malaise. Le mode Confort atténue les effets, il ne
> protège pas : une vitre agitée très vite peut encore faire clignoter l'image.

Une variante de Ricochey, à part du jeu principal : autre nom, autre icône dans le Dock, autres réglages. Un personnage assis
ferme les yeux et sort de son corps ; le couloir devient ce qu'il a dans la tête. On renvoie toujours la boule avec une vitre,
mais chaque objet attrapé emmène dans un autre monde.

| Monde | Ce qu'on y vit |
| --- | --- |
| **Prisme** | Le grand voyage : arcs-en-ciel, cristaux, tapisseries, puis l'envol. |
| **Dub** | Le moment calme : bois, cuivre, braises et une musique dub qui respire. |
| **Enfer** | Le mauvais voyage : la nuit, la chair, les fantômes, la gueule au bout du couloir. |

L'image suit la musique, écrite pour le jeu et jouée par son propre synthétiseur. Les couloirs, les matières et les
apparitions sont calculés par la carte graphique, sans vidéo ni image toute faite.

## Jouer

Mac Apple Silicon, macOS 15 ou ultérieur. Préversion signée localement, non notariée par Apple : au premier lancement, macOS la
refuse. Ouvrir alors Réglages Système, Confidentialité et sécurité, puis choisir « Ouvrir quand même ».

- Souris, clavier ou manette : diriger la vitre et renvoyer la boule.
- Clic gauche, **Q** ou **Espace** : lancer la boule, puis avancer.
- **Échap** : pause. Le mode **Confort** s'y règle : moins d'éclairs et de mouvement, scènes sombres adoucies.
- Au premier lancement, un écran d'avertissement propose de jouer tel quel ou en Confort. Il se relit depuis la pause.

Le jeu n'envoie rien sur Internet. Il garde sur l'ordinateur un journal technique des cinquante dernières séances, dans
`~/Bibliothèque/Application Support/Ricochey Trip`, que l'on peut effacer.

## Construire

Il faut Xcode, Python 3 et Rust. Aucune autre bibliothèque n'est téléchargée.

```bash
bash source/ferro/essai/trip/construire.sh sortie
```

L'application est créée dans `sortie/Ricochey Trip.app`.

## Où trouver quoi

- `JeuTrip.hpp`, `PartieTrip.inl` : les règles propres au voyage, au pas fixe de 1/120 s.
- `Trip.metal`, `Prisme.metal`, `Dub.metal`, `Enfer.metal`, `Astral.metal`, `Murs.metal`, `Voile.metal` : les images.
- `Garde.metal`, `Garde.hpp` : le garde-fou contre les éclairs. Là où l'image clignoterait trop, elle laisse une traînée.
- `son/` : la musique et les bruits. `../semis/` : une petite bibliothèque Rust, sans dépendance.
- `outils/` : robots joueurs, films, mesure des éclairs. [ECLAIRS.md](../../../../ECLAIRS.md) donne les chiffres et leurs limites.
- [MENTIONS.txt](MENTIONS.txt) : les éléments repris d'ailleurs et leurs licences.
