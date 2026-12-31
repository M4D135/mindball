# Mindball

![La vitre et la boule dans le récif.](images/recif.jpg)

> **Avertissement.** Ce jeu contient des éclairs, des mouvements rapides et des scènes sombres (sang, monstres, araignées). Il
> peut provoquer des crises d'épilepsie chez les personnes photosensibles, même sans antécédent. Si vous êtes concerné,
> demandez l'avis d'un médecin avant de jouer. Arrêtez-vous tout de suite en cas de malaise. Le mode Confort atténue les
> effets, il ne protège pas : une vitre agitée très vite peut encore faire clignoter l'image.

Jeu d’arcade en vue subjective. Un couloir, onze mondes, douze adversaires et huit salles secrètes.

**[Télécharger](https://github.com/M4D135/mindball/releases)**

| | |
| --- | --- |
| ![Le couloir sous l'eau, le corail pousse sur les murs.](images/recif.jpg) | ![La rue de Kingston et ses murs d’enceintes.](images/kingston.jpg) |
| ![Un couloir d'hôpital, un médecin de peste attend au bout.](images/asile.jpg) | ![Duel de raquettes face à un automate, avec le score en haut de l’écran.](images/duel.jpg) |

## Jouer

Visez les ouvertures et interceptez la boule quand elle revient. Maintenez le bouton de tir pour accélérer. Pour avancer, faites passer la boule à travers le mur. Trois passages réussis de suite font apparaître un bonus. La boule peut aussi casser des briques sur le retour.

Brossez la bille au moment du service ou du renvoi avec la souris, les flèches ou le stick. Un geste vers le haut donne du lift, la bille monte puis plonge. Vers le bas, la coupe donne la courbe inverse. Un balayage latéral permet de contourner la garde et un geste en diagonale combine les deux effets. Pour jouer à plat, stabilisez la raquette avant le contact.

La jauge en haut à gauche suit la progression vers le gardien. Les huit perles en bas comptent les étapes de la nuit. En duel, le gardien reste dans le décor du lieu. Plus vous avancez, plus il se replace vite et tente de jouer dans l’espace que vous laissez libre. Les salles accessibles par jeton gardent leur propre décor.

En duel, placez la boule hors de portée de la raquette adverse pour marquer sur la paroi du fond. Chaque adversaire a sa façon de défendre et de renvoyer la boule. Remplissez votre ligne de points avant lui.

Gardez la vitre au centre pour laisser passer les produits ou déplacez-la d’un côté pour en prendre un. La première feuille mène à Kingston, les champignons à la forêt géante et la première datura à l’asile. Chaque famille a ses décors et ses musiques. Au sommet, laissez passer les deux objets pour retrouver le couloir commun. Un jeton ouvre une salle d’arcade. La pause donne accès au carnet et au mode Confort, qui réduit les effets et immobilise le cadre de la raquette.

| Action | Commande |
| --- | --- |
| Déplacer la raquette | Souris, flèches ou stick |
| Lancer ou accélérer | Clic, Espace ou bouton A |
| Pause | Échap |
| Recommencer | R |

## Préversion locale 0.4.42 · build 67

### Franchir une cloison

La cloison reste devant vous jusqu’à ce que la bille la traverse complètement. L’avancée ralentit pour s’arrêter à 6,70 m du mur fermé. Après six chocs contre la même cloison, chaque nouveau choc agrandit progressivement la première ouverture, jusqu’à huit crans. Le passage garde sa forme tant qu’une bille le traverse, même si vous en jouez plusieurs. Le compteur repart à zéro à la cloison suivante.

### Reconnaître une trouvaille

La bille reprend les reflets du titre. En Disco, ses facettes tournent et les éclats comptent double. En Boule de feu, les flammes entourent la bille qui transperce les obstacles. Les montants de la raquette et les motifs de la bille changent ensemble. Les yeux rougeoyants signalent un malus.

Les **16 familles de trouvailles** se combinent avec **16 effets temporaires** appelés alliages. Cela donne **192 bonus et 64 malus**. L’affichage indique le sens de l’effet, son nom et le temps restant. L’alliage dure quatre secondes et s’estompe pendant la dernière demi-seconde. La prochaine trouvaille le remplace. Quand l’aide après deux chutes est active, elle suspend le malus de l’alliage.

L’alliage agit sur la largeur de la vitre, la taille de la bille en arène, la cadence, l’avance, l’attraction ou la gravité. Par exemple, avec *Boule de feu* et *Vitre*, vous pouvez transpercer les obstacles et vous disposez temporairement d’une raquette plus large. *Grosse boule* et *Minuscule* modifient aussi le rayon de contact en arène. Dans le couloir, la bille garde son rayon de collision habituel.

Le guide hors ligne **Pouvoirs** montre chaque combinaison. L’aperçu vidéo isole six animations en vue fixe. Le compte à rebours y reste figé pour comparer les matières.

### Contrôles de cette préversion

Les tests locaux couvrent 762 tests Rust, 735 bilans de partie, 109 interactions sur Mac et huit suites natives sur le PC Windows. Les 176 paires d’images Metal et Direct3D présentent un écart absolu moyen de 0,330 sur 255. Pour le duel de référence, 0,148 % des pixels dépassent huit niveaux d’écart sur au moins un canal, sous la limite de 1 %. Les écarts les plus marqués en moyenne concernent le titre. Une seconde série compare les 256 combinaisons dans la même scène sur les deux cartes.

Sur le PC de test, deux captures successives de la première série ont parfois été espacées de plusieurs dizaines de secondes. Ces temps incluent l’initialisation et l’export des images. Ils ne mesurent pas la cadence en jeu. Dans la vue technique `sobre`, le décor peut aussi varier légèrement entre deux prises.

Les [mesures des éclairs](ECLAIRS.md) concernent les parcours automatisés sur Mac. La CI distante du build 67 n’a pas été lancée. La 0.4.41, build 66, reste la version publique.

## Installer

**Mac** · Apple Silicon avec macOS 15 ou ultérieur. La préversion est signée localement et sans notarisation Apple.

**Windows x64** · Décompressez le dossier complet et lancez `Mindball.exe` en laissant `ressources` à côté. Le [guide Windows](source/ferro/windows/README.md) détaille les essais Direct3D 11 et la comparaison avec le rendu Mac.

Au premier lancement, Mindball crée son propre profil. Les réglages, les scores et le carnet restent sur votre ordinateur, dans `~/Library/Application Support/Mindball` sur Mac et `%LOCALAPPDATA%\Mindball` sous Windows.

## Construire

Il faut Xcode, Python 3 et Rust. Le sous-module `ferro-rust` fixe la version du moteur. Une archive de sources complète contient déjà ce dossier. Pour une copie Git, initialisez le sous-module avec `git submodule update --init ferro-rust`. Amorcer le cache Cargo une fois avant la construction hors ligne.

```bash
cargo fetch --locked --manifest-path ferro-rust/Cargo.toml --target aarch64-apple-darwin
bash source/ferro/essai/trip/construire.sh sortie
```

L'application est créée dans `sortie/Mindball.app`.

## Vérifier la physique

Après la compilation sur Mac, depuis la racine du dépôt, ces commandes testent les trajectoires et les collisions sans ouvrir de fenêtre. La dernière simule trois niveaux de jeu avec deux vitesses d’avance.

```bash
export C="$PWD" NOM=controle V="$PWD/travail"
. source/ferro/essai/trip/outils/env.sh
construire
banc banc-libre
banc banc-produits
banc banc-matiere
banc banc-murs 24 650 1
```

Pour contrôler les décors à l’arrêt, utilisez la vue `astral`. La pose technique `sobre` affiche volontairement l’ancien cockpit. La commande suivante garde les sauvegardes du joueur à l’écart et affiche le Récif puis Kingston.

```bash
T=$(mktemp -d)
CFFIXED_USER_HOME="$T" TRIP_POSES_MESURE=3 sortie/Mindball.app/Contents/MacOS/Mindball --poses "$T/vues" 'prisme:3.35+v1+h60,dub:3.5+v2+h50' 1600 1000
```

## Où trouver quoi

Le jeu est dans [`source/ferro/essai/trip/`](source/ferro/essai/trip) :

- `JeuTrip.hpp`, `PartieTrip.inl`, `Trip.hpp`, `Nuit.hpp`, `Bonus.hpp`, `Secrets.hpp` : les règles, au pas fixe de 1/120 s.
- `Prisme*.metal`, `Dub*.metal`, `Enfer*.metal`, `Astral.metal`, `Plateau.metal`, `Ambiance.metal`, `Ouverture.metal`, `Perception.metal`, `Voile.metal` : les images.
- `plateau/` : [origine des modèles et des matières de l’introduction](source/ferro/essai/trip/plateau/ORIGINES.md), import et animation.
- `Rencontre.hpp`, `Rencontres.metal`, `rencontres/` : les gardiens et les salles, un fichier de règles et un d'image chacun.
- `Garde.metal`, `Garde.hpp` : le garde-fou contre les éclairs. Là où l'image clignoterait trop, elle laisse une traînée.
- `son/` : la musique et les bruits. `../semis/` : la bibliothèque Rust de simulation, de progression et de mise en scène, liée à FERRO Arcade.
- `tests/` : les règles, jouées par une main simulée. `outils/` : robots joueurs, films, mesure des éclairs ;
  [ECLAIRS.md](ECLAIRS.md) donne les chiffres et leurs limites.
- [MENTIONS.txt](source/ferro/essai/trip/MENTIONS.txt) : les éléments repris d'ailleurs et leurs licences.

Le reste de `source/ferro` est la part du moteur FERRO (C++ et Metal) dont le jeu a besoin.
