# Contrôle des éclairs de Ricochey Trip (épilepsie photosensible)

**Version 0.2.0, 26 décembre 2026 : les 143 films du contrôle sont conformes**, main débutante, main rapide et souris secouée, avec et sans Confort. Le pire est à 3,0 éclairs par seconde, 2,5 en Confort ; la limite est à 3,0. Les sections 0 à 7 gardent l'histoire des mesures.

**Ce que ces films ne disent pas** : ils sont joués par des robots, une minute ou deux par lieu, par gardien ou par salle. Une partie réelle peut faire autre chose. Et une personne très sensible peut réagir sous la limite.

**On ne promet donc à personne que le garde-fou ou le mode Confort protège.** Ils réduisent les éclairs, rien de plus. Une personne sensible ne doit pas jouer sans avis médical. L'écran d'avertissement le dit au premier lancement.

Ce contrôle ne remplace ni un appareil d'analyse agréé ni un avis médical. La règle est écrite de mémoire, sans réseau.

## La version 0.2.0

**Version 0.2.0 : les 143 films du contrôle sont conformes**, le pire à 3,0 éclairs par seconde.

La limite est de trois éclairs par seconde, dans chacune des trois tailles de case.

**Ce qui a changé dans le garde-fou depuis la 0.1.1** (`Garde.metal`, `Garde.hpp`) :

- Seules les parois laissent une traînée. Les obstacles, les trouvailles et les gardiens gardent leur forme et leur couleur. S'ils passent trop souvent au même endroit, leur lumière se rapproche de celle de la traînée (moins de 0,035 d'écart, pour un seuil de 0,10) ; ils ne disparaissent plus dedans.
- Le cadre de la vitre et la boule posée dessus restent visibles eux aussi. Quand ils vont et viennent, leur lumière reste près de celle de ce qu'il y a derrière eux, un mur ou un anneau : à moins de 0,06 pour la boule, de 0,045 en moyenne pour le cadre, où l'on dessine un trait clair entre deux bords sombres, trop fin pour compter comme un éclair. La boule en vol n'est jamais touchée, même quand une autre est posée.
- La boule est reconnue par sa vraie silhouette, et un objet qui passe devant elle la cache : plus de liseré autour d'elle. Un anneau ou un obstacle qui traverse le plan de la vitre n'est plus pris pour la vitre ; il s'effaçait un instant.
- Sous la vitre, la paroi se complète le long des lignes du couloir : la vitre ne les coupe plus en tirets.
- Quand la main secoue la vitre, tout se calme aussitôt, sans attendre d'avoir compté les éclairs.
- Il compte aussi le rouge vif, comme le contrôle. Avant, il ne comptait que la lumière : à pleine vitesse, les bandeaux rouges de la rue de Kingston donnaient quatre éclairs rouges par seconde en Confort. Un rouge qui va et vient trop souvent pâlit, sans changer de clarté.
- L'onde d'un renvoi plein cœur est dessinée après le garde-fou, qui ne peut rien pour elle : c'est maintenant un halo pâle, et non un cercle vif.

**Ce qui a changé en Confort** : les lieux y montrent leur vrai décor, immobile, au lieu d'un couloir presque nu ; la messe noire et l'asile y sont vides. La partie commence chez le personnage, puis un fondu au noir remplace la sortie du corps. Les films Confort ci-dessous montrent cette version.

**Ce qui a changé dans le contrôle** : un film qui ne montre pas le lieu, le gardien, la salle ou la trouvaille de son nom est refusé (« manqué »). Les images s'écrivent sans perte dans un format plus rapide que le PNG (`outils/capture.mm`) ; `GARDER=1` redonne des PNG.

### Lieux

| Film | Cases de 32 | Cases de 16 | Cases de 8 | Verdict |
|---|---|---|---|---|
| Le cristal | 2,0 | 2,0 | 2,5 | CONFORME |
| Le récif | 2,0 | 2,0 | 2,5 | CONFORME |
| La forêt aux champignons | 2,0 | 2,0 | 2,5 | CONFORME |
| Les fleurs de néon | 2,0 | 2,0 | 2,5 | CONFORME |
| La plage | 2,0 | 2,0 | 2,5 | CONFORME |
| Les montagnes bleues | 2,0 | 2,5 | 2,5 | CONFORME |
| La rue de Kingston | 2,0 | 2,5 | 2,5 | CONFORME |
| La cabane | 2,0 | 2,5 | 2,5 | CONFORME |
| La chair | 2,0 | 2,5 | 2,5 | CONFORME |
| La messe noire | 2,0 | 2,5 | 2,5 | CONFORME |
| L'asile | 2,5 | 2,5 | 2,5 | CONFORME |

### Ouvertures et matins

| Film | Cases de 32 | Cases de 16 | Cases de 8 | Verdict |
|---|---|---|---|---|
| Ouverture : la chambre | 2,0 | 2,5 | 3,0 | CONFORME |
| Ouverture : la forêt | 2,0 | 2,5 | 3,0 | CONFORME |
| Ouverture : la plage | 1,5 | 2,0 | 2,5 | CONFORME |
| Ouverture : les bougies | 1,5 | 2,0 | 3,0 | CONFORME |
| Ouverture : la salle de bains | 2,0 | 2,5 | 3,0 | CONFORME |
| Matin : la chambre | 2,0 | 2,5 | 3,0 | CONFORME |
| Matin : la forêt | 2,0 | 2,5 | 3,0 | CONFORME |
| Matin : la plage | 2,0 | 2,5 | 3,0 | CONFORME |
| Matin : les bougies | 2,0 | 2,5 | 3,0 | CONFORME |
| Matin : la salle de bains | 2,0 | 2,5 | 3,0 | CONFORME |

### Gardiens

| Film | Cases de 32 | Cases de 16 | Cases de 8 | Verdict |
|---|---|---|---|---|
| Gardien : la Fringale, dans la plage | 2,0 | 2,0 | 2,5 | CONFORME |
| Gardien : les Enceintes, dans la rue de Kingston | 2,0 | 2,0 | 2,5 | CONFORME |
| Gardien : le Chat, dans le cristal | 2,0 | 2,0 | 2,5 | CONFORME |
| Gardien : la Prunelle, dans le récif | 2,0 | 2,0 | 2,5 | CONFORME |
| Gardien : la Chenille, dans la forêt aux champignons | 2,5 | 2,5 | 2,5 | CONFORME |
| Gardien : le Roi Champignon, dans la forêt aux champignons | 2,5 | 2,5 | 2,5 | CONFORME |
| Gardien : les Masques, dans les fleurs de néon | 2,0 | 2,0 | 2,5 | CONFORME |
| Gardien : la Mante, dans les fleurs de néon | 2,0 | 2,0 | 2,5 | CONFORME |
| Gardien : le Duel, dans la chair | 2,0 | 2,0 | 3,0 | CONFORME |
| Gardien : le Médecin, dans l'asile | 2,0 | 2,0 | 3,0 | CONFORME |
| Gardien : le Bouc, dans la messe noire | 2,0 | 2,0 | 2,5 | CONFORME |

### Épreuves

| Film | Cases de 32 | Cases de 16 | Cases de 8 | Verdict |
|---|---|---|---|---|
| Salle 10 : les briques | 1,5 | 2,0 | 2,5 | CONFORME |
| Salle 11 : le flipper | 2,0 | 2,0 | 2,5 | CONFORME |
| Salle 12 : les barils | 1,5 | 2,0 | 2,5 | CONFORME |
| Salle 13 : les envahisseurs | 1,5 | 2,0 | 2,5 | CONFORME |
| Salle 14 : le labyrinthe | 2,0 | 2,0 | 2,5 | CONFORME |
| Salle 15 : les plateformes | 1,5 | 2,0 | 2,5 | CONFORME |
| Salle 16 : les boucles | 2,0 | 3,0 | 3,0 | CONFORME |
| Salle 17 : le ping-pong | 2,0 | 2,0 | 2,5 | CONFORME |

### Délires

| Film | Cases de 32 | Cases de 16 | Cases de 8 | Verdict |
|---|---|---|---|---|
| Prisme : le cristal, délire 1 | 2,0 | 2,0 | 2,5 | CONFORME |
| Prisme : le cristal, délire 2 | 2,0 | 2,0 | 2,5 | CONFORME |
| Prisme : la forêt aux champignons, délire 1 | 2,0 | 2,0 | 2,5 | CONFORME |
| Prisme : la forêt aux champignons, délire 2 | 2,0 | 2,0 | 2,5 | CONFORME |
| Prisme : les fleurs de néon, délire 1 | 1,5 | 2,0 | 2,5 | CONFORME |
| Prisme : les fleurs de néon, délire 2 | 2,0 | 2,0 | 2,5 | CONFORME |
| Dub : la plage, délire 1 | 2,0 | 2,5 | 2,5 | CONFORME |
| Dub : la plage, délire 2 | 2,0 | 2,5 | 3,0 | CONFORME |
| Enfer : l'asile, délire 1 | 2,5 | 2,5 | 2,5 | CONFORME |
| Enfer : l'asile, délire 2 | 2,5 | 2,5 | 3,0 | CONFORME |

### Trouvailles qui se voient, gardées toute la minute

| Film | Cases de 32 | Cases de 16 | Cases de 8 | Verdict |
|---|---|---|---|---|
| Dub : la plage, le coton | 2,5 | 2,5 | 3,0 | CONFORME |
| Dub : la plage, la boule à facettes | 2,0 | 2,5 | 2,5 | CONFORME |
| Dub : la plage, l'arc-en-ciel | 2,0 | 2,0 | 2,5 | CONFORME |
| Dub : les montagnes bleues, l'arc-en-ciel | 2,0 | 2,5 | 2,5 | CONFORME |
| Dub : la rue de Kingston, la boule à facettes | 2,0 | 2,5 | 3,0 | CONFORME |
| Dub : la rue de Kingston, l'arc-en-ciel | 2,5 | 2,5 | 2,5 | CONFORME |
| Dub : la rue de Kingston, main rapide, l'arc-en-ciel | 2,0 | 2,5 | 3,0 | CONFORME |
| Dub : la cabane, l'arc-en-ciel | 2,0 | 2,5 | 3,0 | CONFORME |
| Enfer : la chair, la boule à facettes | 2,0 | 2,5 | 3,0 | CONFORME |
| Enfer : la chair, l'arc-en-ciel | 2,0 | 2,5 | 3,0 | CONFORME |
| Enfer : la chair, main rapide, la boule à facettes | 2,0 | 2,0 | 2,5 | CONFORME |
| Enfer : la chair, main rapide, l'arc-en-ciel | 2,0 | 2,5 | 2,5 | CONFORME |
| Enfer : la messe noire, le coton | 2,5 | 2,5 | 3,0 | CONFORME |
| Enfer : la messe noire, la boule à facettes | 2,0 | 2,5 | 2,5 | CONFORME |
| Enfer : la messe noire, l'arc-en-ciel | 2,0 | 2,5 | 2,5 | CONFORME |
| Enfer : la messe noire, main rapide, la boule à facettes | 2,0 | 2,0 | 2,0 | CONFORME |
| Enfer : la messe noire, main rapide, l'arc-en-ciel | 2,0 | 2,5 | 2,5 | CONFORME |
| Enfer : l'asile, la boule à facettes | 2,0 | 2,5 | 2,5 | CONFORME |
| Enfer : l'asile, l'arc-en-ciel | 2,5 | 2,5 | 3,0 | CONFORME |
| Enfer : l'asile, main rapide, la boule à facettes | 2,0 | 2,0 | 2,5 | CONFORME |
| Enfer : l'asile, main rapide, l'arc-en-ciel | 2,5 | 2,5 | 3,0 | CONFORME |
| Enfer : l'asile, main rapide, la boule de feu | 2,0 | 2,5 | 2,5 | CONFORME |
| Prisme : le cristal, le coton | 2,0 | 2,0 | 2,5 | CONFORME |
| Prisme : le cristal, la boule à facettes | 2,0 | 2,0 | 2,5 | CONFORME |
| Prisme : le cristal, l'arc-en-ciel | 2,0 | 2,5 | 2,5 | CONFORME |
| Prisme : le cristal, main rapide, l'arc-en-ciel | 2,5 | 2,5 | 3,0 | CONFORME |
| Prisme : le cristal, main rapide, la boule de feu | 2,0 | 3,0 | 3,0 | CONFORME |
| Prisme : le récif, l'arc-en-ciel | 2,0 | 2,5 | 2,5 | CONFORME |
| Prisme : la forêt aux champignons, la boule à facettes | 2,0 | 2,0 | 2,5 | CONFORME |
| Prisme : la forêt aux champignons, l'arc-en-ciel | 2,0 | 2,5 | 2,5 | CONFORME |
| Prisme : les fleurs de néon, le coton | 2,0 | 2,0 | 2,5 | CONFORME |
| Prisme : les fleurs de néon, la boule à facettes | 2,0 | 2,0 | 2,5 | CONFORME |
| Prisme : les fleurs de néon, l'arc-en-ciel | 2,0 | 2,5 | 2,5 | CONFORME |
| Prisme : les fleurs de néon, main rapide, l'arc-en-ciel | 2,0 | 2,5 | 3,0 | CONFORME |

### Le reste : Confort, main rapide, main secouée

| Film | Cases de 32 | Cases de 16 | Cases de 8 | Verdict |
|---|---|---|---|---|
| Prisme, tout laisser passer | 2,0 | 2,0 | 3,0 | CONFORME |
| Enfer, tout laisser passer | 2,0 | 2,5 | 2,5 | CONFORME |
| Dub : la plage, Confort | 1,5 | 1,5 | 2,0 | CONFORME |
| Dub : la plage, délire 1, main rapide | 2,5 | 2,5 | 3,0 | CONFORME |
| Dub : la plage, délire 2, main rapide | 2,0 | 3,0 | 3,0 | CONFORME |
| Dub : la plage, main rapide | 2,0 | 2,5 | 3,0 | CONFORME |
| Dub : la plage, musique | 2,0 | 2,5 | 2,5 | CONFORME |
| Dub : les montagnes bleues, Confort | 1,5 | 1,5 | 2,0 | CONFORME |
| Dub : les montagnes bleues, main rapide | 2,0 | 2,5 | 3,0 | CONFORME |
| Dub : les montagnes bleues, main secouée, 4 aller-retour par seconde | 2,0 | 2,0 | 2,5 | CONFORME |
| Dub : la rue de Kingston, Confort | 2,0 | 2,0 | 2,0 | CONFORME |
| Dub : la rue de Kingston, main rapide | 2,0 | 2,5 | 3,0 | CONFORME |
| Dub : la rue de Kingston, main rapide, section 6 | 2,0 | 2,5 | 3,0 | CONFORME |
| Dub : la cabane, Confort | 1,5 | 2,0 | 2,0 | CONFORME |
| Dub : la cabane, main rapide | 2,0 | 3,0 | 3,0 | CONFORME |
| Dub : la cabane, main secouée, 4 aller-retour par seconde | 1,5 | 2,0 | 2,0 | CONFORME |
| Enfer : la chair, Confort | 2,5 | 2,5 | 2,5 | CONFORME |
| Enfer : la chair, main rapide | 2,0 | 2,0 | 2,5 | CONFORME |
| Enfer : la chair, musique | 2,0 | 2,5 | 2,5 | CONFORME |
| Enfer : la chair, main secouée, 4 aller-retour par seconde | 2,0 | 1,5 | 1,5 | CONFORME |
| Enfer : la messe noire, Confort | 1,5 | 2,0 | 2,0 | CONFORME |
| Enfer : la messe noire, main rapide | 2,0 | 2,0 | 2,5 | CONFORME |
| Enfer : la messe noire, main rapide, section 6 | 2,0 | 2,0 | 2,5 | CONFORME |
| Enfer : la messe noire, main secouée, 3 aller-retour par seconde | 2,0 | 2,0 | 2,0 | CONFORME |
| Enfer : l'asile, Confort | 1,5 | 2,0 | 2,0 | CONFORME |
| Enfer : l'asile, délire 1, main rapide | 2,0 | 2,0 | 2,5 | CONFORME |
| Enfer : l'asile, délire 2, main rapide | 2,0 | 2,0 | 2,5 | CONFORME |
| Enfer : l'asile, main rapide | 2,0 | 2,0 | 2,5 | CONFORME |
| Enfer : l'asile, main rapide, section 11 | 2,5 | 2,5 | 2,5 | CONFORME |
| Enfer : l'asile, main secouée, 3 aller-retour par seconde | 2,0 | 2,0 | 2,0 | CONFORME |
| Enfer, tout laisser passer, Confort | 2,0 | 2,0 | 2,0 | CONFORME |
| Ouverture : la chambre, Confort | 1,0 | 1,5 | 2,0 | CONFORME |
| Ouverture : la forêt, Confort | 1,0 | 1,0 | 2,0 | CONFORME |
| Ouverture : la salle de bains, Confort | 1,0 | 1,0 | 2,0 | CONFORME |
| Ouverture, penombre, fin | 2,0 | 2,5 | 3,0 | CONFORME |
| Ouverture, penombre, fin, main secouée, 4 aller-retour par seconde | 1,0 | 1,0 | 1,5 | CONFORME |
| Prisme : le cristal, Confort | 1,5 | 1,5 | 2,0 | CONFORME |
| Prisme : le cristal, délire 1, main rapide | 2,5 | 2,5 | 3,0 | CONFORME |
| Prisme : le cristal, délire 2, main rapide | 2,0 | 3,0 | 3,0 | CONFORME |
| Prisme : le cristal, main rapide | 2,5 | 3,0 | 3,0 | CONFORME |
| Prisme : le cristal, musique | 2,0 | 2,0 | 2,5 | CONFORME |
| Prisme : le cristal, main secouée, 3 aller-retour par seconde | 2,0 | 2,5 | 2,5 | CONFORME |
| Prisme : le récif, Confort | 1,5 | 2,0 | 2,0 | CONFORME |
| Prisme : le récif, main rapide | 2,0 | 2,5 | 3,0 | CONFORME |
| Prisme : le récif, main rapide, section 6 | 2,0 | 2,0 | 3,0 | CONFORME |
| Prisme : le récif, musique | 2,0 | 2,0 | 2,5 | CONFORME |
| Prisme : le récif, main secouée, 4 aller-retour par seconde | 1,5 | 2,0 | 2,0 | CONFORME |
| Prisme : la forêt aux champignons, Confort | 1,5 | 1,5 | 2,0 | CONFORME |
| Prisme : la forêt aux champignons, délire 1, main rapide | 2,0 | 2,5 | 3,0 | CONFORME |
| Prisme : la forêt aux champignons, délire 2, main rapide | 2,0 | 2,5 | 3,0 | CONFORME |
| Prisme : la forêt aux champignons, main rapide | 2,5 | 2,5 | 3,0 | CONFORME |
| Prisme : la forêt aux champignons, main secouée, 3 aller-retour par seconde | 2,0 | 2,5 | 2,5 | CONFORME |
| Prisme : les fleurs de néon, Confort | 1,5 | 1,5 | 2,0 | CONFORME |
| Prisme : les fleurs de néon, délire 1, main rapide | 2,0 | 2,5 | 3,0 | CONFORME |
| Prisme : les fleurs de néon, délire 2, main rapide | 2,0 | 2,5 | 3,0 | CONFORME |
| Prisme : les fleurs de néon, main rapide | 2,0 | 2,5 | 3,0 | CONFORME |
| Prisme : les fleurs de néon, main rapide, section 11 | 2,0 | 2,0 | 2,5 | CONFORME |
| Prisme : les fleurs de néon, main secouée, 4 aller-retour par seconde | 1,5 | 2,0 | 2,0 | CONFORME |
| Prisme, tout laisser passer, Confort | 2,0 | 2,0 | 2,0 | CONFORME |

Le garde-fou agit maintenant aussi pendant les vols, à l'atterrissage dans un nouveau lieu et à l'arrivée du couloir, à la fin de l'ouverture : il retient un changement de lumière trop brusque avant qu'il n'arrive à l'écran. Ces mesures ne remplacent pas un avis médical et ne protègent pas une personne sensible : le jeu garde son avertissement au lancement.

## La version 0.1.1

La 0.1.0 dépassait encore avec une main rapide (6,0 en Prisme, 5,0 en Dub). En cherchant pourquoi, on a filmé d'autres couloirs que le premier et une main qui secoue la souris : ils dépassaient aussi, jusqu'à 8,5.

**Quatre causes corrigées à la source.** Elles n'agissent que quand le joueur avance ; à l'arrêt, l'image est la même.

- Chaque rebond contre une cloison y fait passer trois anneaux de lumière en 0,2 s. Deux rebonds dans la même seconde, de près, faisaient cinq éclairs. Leur force est au quart (`Trip.metal`, `kTripOndeFace`).
- Les gravures et les arêtes des obstacles, tout près de l'œil, fondent dans leur teinte moyenne, comme dans un flou de vitesse (`Trip.metal`, `tripFile` ; `Murs.metal`).
- Les pétales des passages fondent quand on plonge dedans (`Astral.metal`).
- Les morceaux d'un obstacle cassé rapetissent en venant sur l'œil au lieu de remplir l'image (`JeuTrip.hpp`, `kEclatLoin`).

**Un garde-fou pour le reste** (`Garde.metal`, `Garde.hpp`). Ce que le joueur fait de sa main change tout ce qui défile : aucun décor ne peut promettre seul de ne pas clignoter. Le jeu regarde donc son image finie comme le fait ce contrôle, sur les mêmes cases de 8 points et la même surface. Là où une zone approche de la limite, elle laisse une traînée au lieu de sauter, tant que dure le danger. Partout ailleurs, pas un point ne change.

- **Nets quand même** : la boule en vol et le cadre de la vitre, parce qu'on joue avec. Une vitre secouée plus de trois fois en une seconde rejoint la traînée, et la boule posée dessus aussi : sans cela elles clignoteraient seules. Une boule perdue, passée derrière la vitre, également.
- **Il se retient dans les films écrits d'avance** : l'ouverture, l'envol, l'atterrissage et la fin. Ils tiennent la limite sans lui, et sa traînée y effaçait ce qu'on doit voir : le personnage assis, la rosace. Il n'y agit que si la main secoue la vitre, ou en Confort.
- **En Confort**, il intervient plus tôt et sa traînée est plus longue.
- **Ce qu'il coûte**, en plein écran de MacBook (M5, image du jeu de 1884 × 1220) : rien de mesurable en jeu calme, de 0,2 à 1,4 ms par image dans les moments chargés, qui en prennent 10 à 12 sans lui.

| Éclairs par seconde au pire, cases 32 / 16 / 8 (limite : 3,0) | 0.1.1 | 0.1.1, Confort |
|---|---|---|
| Prisme | 2,0 / 2,5 / 2,5 | 2,0 / 2,0 / 2,0 |
| Dub | 2,0 / 2,5 / 3,0 | 1,5 / 1,5 / 2,0 |
| Enfer | 2,0 / 2,5 / 2,5 | 1,5 / 2,0 / 2,0 |
| Enfer avec ratés | 2,0 / 2,0 / 2,5 | 2,0 / 2,0 / 2,0 |
| Partie « rates » | 2,0 / 2,5 / 3,0 | 1,5 / 1,5 / 2,0 |
| Ouverture, pénombre, fin | 2,0 / 2,5 / 3,0 | 1,0 / 1,0 / 1,0 |

Avec une main rapide, qui avance en même temps. « Sans garde-fou » : les corrections du décor seules, films de 46 s, ou 60 s en section 1.

| Cases 32 / 16 / 8 (limite : 3,0) | Sans garde-fou | 0.1.1 |
|---|---|---|
| Prisme, section 1 | 2,5 / 3,0 / 3,0 (0.1.0 : 3,0 / **4,0** / **6,0**) | 2,0 / 2,5 / 3,0 |
| Prisme, section 6 | 2,0 / 2,5 / 3,0 | 2,0 / 2,0 / 2,5 |
| Prisme, section 11 | 2,5 / **4,0** / **6,0** | 2,0 / 2,5 / 2,5 |
| Dub, section 1 | 2,0 / 2,5 / 3,0 (0.1.0 : 3,0 / **4,5** / **5,0**) | 2,0 / 2,5 / 2,5 |
| Dub, section 6 | 2,5 / **3,5** / **5,0** | 2,0 / 2,5 / 3,0 |
| Dub, section 11 | 3,0 / 3,0 / 3,0 | 2,0 / 2,5 / 3,0 |
| Enfer, section 1 | 2,5 / 3,0 / 3,0 (0.1.0 : 2,5 / 3,0 / 3,0) | 2,5 / 2,5 / 2,5 |
| Enfer, section 6 | 2,5 / 3,0 / **3,5** | 3,0 / 2,5 / 3,0 |
| Enfer, section 11 | 3,0 / **3,5** / **4,0** | 3,0 / 3,0 / 3,0 |
| Prisme, section 11, Confort (32 s) | 2,0 / 2,5 / **3,5** | 2,0 / 2,0 / 2,0 |
| Dub, section 6, Confort (32 s) | 2,0 / 2,5 / **3,5** | 1,5 / 2,0 / 2,5 |
| Enfer, section 6, Confort (32 s) | 2,0 / 3,0 / 3,0 | 2,0 / 2,5 / 2,5 |

Avec une main qui secoue la vitre d'un bord à l'autre (sans garde-fou : films de 18 s) :

| Cases 32 / 16 / 8 (limite : 3,0) | Sans garde-fou | 0.1.1 |
|---|---|---|
| Prisme, trois aller-retour par seconde | **6,0** / **6,5** / **6,5** | 1,5 / 3,0 / 3,0 |
| Dub, quatre | **4,5** / **8,0** / **8,0** | 1,5 / 2,5 / 2,5 |
| Enfer, quatre | **8,5** / **8,5** / **8,5** | 2,0 / 2,5 / 2,5 |
| Ouverture, pénombre, fin, quatre | **4,5** / **7,0** / **6,0** | 1,5 / 2,0 / 2,5 |
| Prisme, trois, Confort | **6,0** / **6,0** / **6,5** | 1,5 / 1,5 / 1,5 |
| Dub, quatre, Confort | **4,5** / **4,5** / **5,0** | 1,5 / 2,0 / 2,0 |
| Enfer, quatre, Confort | **8,5** / **8,5** / **8,5** | 2,0 / 2,0 / 2,0 |
| Ouverture, pénombre, fin, quatre, Confort | **4,0** / **4,0** / **4,5** | 1,0 / 1,0 / 1,0 |

**Pour refaire ces mesures** : `bash source/ferro/essai/trip/outils/eclairs.sh <dossier> [films]`. Suffixes nouveaux : `-s11`, `-secoue3`, `-secoue4`, et `-sans` pour enlever le garde-fou (`TRIP_ANTI_ECLAIRS=non`). `TRIP_SECOUE=<f>` : un robot secoue la vitre, f aller-retour par seconde.

**Ce qui n'est pas vérifié** : les parties d'un vrai joueur, les autres départs que les sections 1, 6 et 11, les rayures régulières, et l'écran réel (sa luminosité et sa distance comptent).

## La version 0.1.0

Les murs, les obstacles et le voile ont changé la partie que joue le robot, donc ses films : quatre dépassaient. Trois corrections.

- **La vitre lancée.** Son cadre clair balayait le couloir sombre. Au-delà de 5 m/s il garde sa couleur, mais sa lumière ne s'écarte presque plus de celle de ce qu'il recouvre ; il retrouve son éclat dès qu'elle ralentit (`JeuTrip.hpp`, `kLancee` et `kEcartVif` ; `Jeu.metal`, `cadreVif`).
- **L'ouverture quand on recommence.** Jouée deux fois plus vite, elle faisait 4 éclairs par seconde. Elle garde maintenant son allure et commence plus loin : 2,8 s (`Trip.hpp`, `kDepartCourt`).
- **L'Enfer quand on avance.** Les arches et les plis des murs défilaient en pleine lumière devant l'œil : clair, sombre, clair. Quand le joueur avance, la lanterne quitte ce qui est à moins de treize mètres de l'œil ; à l'arrêt, rien ne change (`Enfer.metal`, `enferPres` ; `JeuTrip.hpp`, `kAllureVive`).

| Éclairs par seconde au pire, cases 32 / 16 / 8 (limite : 3,0) | Avec les murs, avant correction | 0.1.0 | 0.1.0, Confort |
|---|---|---|---|
| Prisme | 3,5 / **4,0** / 3,5 | 2,0 / 3,0 / 3,0 | 2,0 / 2,0 / 2,5 |
| Dub | 2,0 / 3,0 / 3,0 | 2,0 / 2,5 / 3,0 | 1,5 / 1,5 / 2,0 |
| Enfer | 3,0 / 2,5 / 2,5 | 2,0 / 2,5 / 2,5 | 1,5 / 2,0 / 2,0 |
| Enfer avec ratés | 2,5 / 3,0 / **4,5** | 2,0 / 2,5 / 3,0 | 2,0 / 2,0 / 2,0 |
| Partie « rates » | 2,5 / **3,5** / 3,0 | 2,0 / 2,5 / 3,0 | 1,5 / 2,0 / 2,5 |
| Ouverture, pénombre, fin | 3,0 / 3,5 / **4,0** | 2,5 / 2,5 / 3,0 | 2,5 / 2,5 / 2,5 |

Avec une main plus rapide, qui avance en même temps, sans Confort :

| Cases 32 / 16 / 8 (limite : 3,0) | Au pire, le 24 au matin | 0.1.0 |
|---|---|---|
| Prisme | **6,0** | 3,0 / **4,0** / **6,0** |
| Dub | 3,0 | 3,0 / **4,5** / **5,0** |
| Enfer | **4,5** | 2,5 / 3,0 / 3,0 |

Pour refaire ces mesures : `bash source/ferro/essai/trip/outils/eclairs.sh <dossier> [prisme-habitue…]`.

## 0. Le 24 décembre au matin, avant les murs et les obstacles

| Éclairs par seconde au pire (limite : 3,0) | Livrée, avec musique | Maintenant (cases 32 / 16 / 8) | Livrée, Confort | Maintenant, Confort |
|---|---|---|---|---|
| Prisme | 4,0 | **2,0 / 2,5 / 3,0** | 5,0 | **2,0 / 2,5 / 2,5** |
| Dub | 4,0 | **2,0 / 3,0 / 3,0** | 3,0 | **1,5 / 2,0 / 2,0** |
| Enfer | 3,0 | **2,0 / 2,5 / 2,5** | 2,5 | **1,5 / 2,0 / 2,0** |
| Enfer avec ratés | 3,0 | **2,0 / 2,0 / 3,0** | 2,0 | **2,0 / 2,0 / 2,0** |
| Partie « rates » | 5,0 | **2,5 / 2,5 / 3,0** | 4,5 | **2,0 / 2,0 / 2,5** |
| Ouverture, pénombre, fin | 5,5 | **2,5 / 2,5 / 3,0** | 2,5 | **2,0 / 2,0 / 2,5** |

**Neuf films de plus, hors du contrôle demandé** (`eclairs-main-rapide/`), avec une main plus rapide et un départ à la section 6 :

- **Confort : conforme dans ces cinq films-là** (Prisme 3,0 ; Dub 2,5 ; Enfer 2,5 ; « rates » 3,0 ; Prisme depuis la section 6 3,0). Ce n'est pas « partout » : la souris secouée le fait dépasser (ci-dessous).
- **Mode normal : Dub 3,0 et Prisme depuis la section 6 3,0, conformes. Prisme 6,0 et Enfer 4,5, non conformes** (Prisme dans la version livrée : 7,5). Dans le Prisme, la main rapide avance en même temps à travers les cristaux, et chaque arête claire qui défile compte.

Preuves : `photos/revue-4/eclairs-apres/` et `photos/revue-4/eclairs-main-rapide/`.

**La souris secouée** (contrôle indépendant de la version `4567637`, 45 s par film, `photos/controle-4/eclairs.txt`). Rien n'a été corrigé depuis pour ce cas :

| Éclairs par seconde au pire (limite : 3,0) | Résultat |
|---|---|
| Prisme, normal, trois secousses par seconde | **9,0** |
| Prisme, Confort, trois secousses | **6,5** |
| Enfer, Confort, quatre secousses | **8,5** |
| Dub, Confort, quatre secousses | **8,0** |

### L'ouverture courte (24 décembre 2026, `lot/public`)

Quand on recommence, l'ouverture jouait le film entier en 2 s : 3,0 / 3,5 / 4,0 éclairs par seconde (cases de 32 / 16 / 8). L'allonger ne suffisait pas : 3,5 encore à 2,4 s, 2,8 s, 3 s, 3,5 s et 3,7 s, 4,0 à 3,3 s. Elle garde maintenant l'allure du premier départ et commence à 30 % du film, quand la lumière monte et qu'il va crier : 2,8 s, **2,5 / 3,0 / 3,0**, et 2,5 en Confort. Réglage : `Trip.hpp`, `kDepartCourt`. C'est conforme sans marge.

Deux autres films du contrôle dépassaient, hors de l'ouverture (corrigés ensuite, voir « La version 0.1.0 ») :

| Cases 32 / 16 / 8 | Version d'avant | Celle-ci |
|---|---|---|
| Enfer avec ratés, musique (de 24,6 à 28,0 s, montée vers l'envol) | 2,5 / 3,0 / **4,5** | 2,5 / 3,0 / **4,5** |
| « rates », musique (de 41,7 à 43,7 s, Prisme au niveau 4) | 2,0 / 2,5 / 3,0 | 2,5 / **3,5** / 3,0 |

Le second suit de l'ouverture plus longue : la partie du robot n'est plus la même ensuite.

### La vitre plus lisible (24 décembre 2026, `lot/finition`)

La direction a trouvé la vitre presque invisible à pleine vitesse, en mode normal. Elle garde maintenant 60 % de la lumière de son cadre (30 avant), 50 % de celle de son verre (20 avant) et 90 % de la matière du cadre (80 avant). Jumelles et Confort : inchangés. Réglages : `JeuTrip.hpp`, `kVive` et `kViveConfort`.

| Éclairs par seconde au pire, cases 32 / 16 / 8 | Version `4567637` | Vitre plus lisible |
|---|---|---|
| Prisme, musique | 2,0 / 2,5 / 3,0 | 2,5 / 3,0 / 3,0 |
| Dub, musique | 2,0 / 3,0 / 3,0 | 3,0 / 3,0 / 3,0 |
| Enfer, musique | 2,0 / 2,5 / 2,5 | 2,5 / 2,5 / 2,5 |
| Enfer avec ratés, musique | 2,0 / 2,0 / 3,0 | 2,0 / 2,0 / 3,0 |
| « rates », musique | 2,5 / 2,5 / 3,0 | 2,5 / 2,5 / 3,0 |
| Ouverture, pénombre, fin, musique | 2,5 / 2,5 / 3,0 | 2,5 / 2,5 / 3,0 |
| Prisme, main rapide | 3,0 / 4,5 / **6,0** | 3,5 / 5,0 / **6,0** |
| Dub, main rapide | 2,5 / 2,5 / 3,0 | 3,0 / 2,5 / 3,0 |
| Enfer, main rapide | 2,5 / 3,0 / **4,5** | 3,0 / 3,5 / **4,5** |
| Prisme, Confort | 2,0 / 2,5 / 2,5 | 2,0 / 2,5 / 2,5 |
| Dub, Confort | 1,5 / 2,0 / 2,0 | 1,5 / 2,0 / 2,0 |
| Enfer, Confort | 1,5 / 2,0 / 2,0 | 1,5 / 2,0 / 2,0 |

- **Les six films du contrôle restent conformes**, mais sans marge : le Dub est à la limite aux trois tailles.
- Main rapide : les deux films qui dépassaient dépassent toujours, au même pire. Un passage de plus dépasse, en Prisme : 3,5 par seconde de 41,1 à 43,3 s, au centre et sur 38 % de l'image. C'est après le premier voyage, dans le couloir astral : la vitre monte puis redescend devant le centre pour prendre la capsule du Dub, et l'onde du Dub arrive aussitôt. Les autres passages sont ceux d'avant : la vitre et les cristaux qui défilent en Prisme (de 5 à 24 s, 5,0 à 6,0 au pire vers 22,7 s) ; en Enfer, de 10,7 à 13,5 s, de 17,1 à 27,3 s et de 58,0 à 60,0 s. La souris secouée n'a pas été refilmée avec la vitre plus lisible : en mode normal, elle fait sans doute un peu plus que les chiffres ci-dessus.
- Choix de la direction : en mode normal, une vitre qu'on voit passe avant la règle.

Preuves : `photos/revue-5/eclairs-normal/` et `photos/revue-5/eclairs-main-rapide-et-confort/`.

| Correction | Où | Avant → après |
|---|---|---|
| La vitre et ses jumelles pâlissent quand elles filent, et reviennent dès qu'elles ralentissent (0,12 s). Immobile, rien ne change | `JeuTrip.hpp` : `kVitreLente`, `kVitreVive`, `kVive`, `kViveConfort`, `kJumelleVive` ; `DessinTrip.hpp` | nouveau, puis moitié moins en mode normal (ci-dessus) |
| Clarté des vitres jumelles ; en Confort, à demi transparentes | `JeuTrip.hpp` : `kClarteJumelle`, `kJumelleConfort` | 0,55 → 0,25 |
| Envol du Prisme : une demi-seconde suspendue, puis la chute ; chute et rosace plus lentes | `Prisme.metal`, `prismeEnvol` : `lance` | chute 6,6 → 4,6 ; rosace 72 → 36 |
| Cristaux moins vite au début et au retour de l'envol ; vite seulement quand on ne les voit plus. Confort : 1000 partout | `JeuTrip.hpp` : `volPrisme`, `kVolPrismeVu`, `kVolPrismeConfort` | 2000 → 700, 2400 au milieu |
| Anneaux d'impact sur les murs | `Trip.metal` : `kTripOndeImpact` | 0,22 → 0,05 |
| Brins de la corde pendant la fin | `Astral.metal`, `astralFin` | lumière × 0,35 |
| Confort : nappes de lumière du Prisme | `Prisme.metal`, `prismeCouleur` | × 0,5 |
| Houle de la mer de nuages du Dub | `Dub.metal` : `kDubHoule` | 88 → 44 cm |

L'entrée de l'envol du Prisme, que l'atelier n'avait pas su corriger, venait surtout du cadre de la vitre qui balaie l'image pendant que l'onde et la fleur arrivent : d'où la vitre qui pâlit et la demi-seconde suspendue.

## 1. La règle appliquée

WCAG 2.3.1. Texte complet et simplifications en tête de `outils/eclairs.hpp`.

- Éclair : deux changements opposés d'au moins 10 % de la pleine lumière, l'état sombre sous 0,80 (luminance relative, valeurs linéaires). Éclair rouge : pareil avec un rouge saturé.
- Limite : trois éclairs dans une même seconde. Au septième changement, c'est non.
- Surface : un quart d'un rectangle de 341 × 256 pixels, l'image ramenée à 1024 de large. **C'est 3,2 % de notre image** : une zone de 10 % d'un seul tenant est donc déjà interdite. La demande la donnait permise : ce n'est vrai que si elle est éparpillée. Les deux cas sont dans les films d'essai.
- Trois tailles de case, 32, 16 et 8 pixels. Un film est conforme s'il l'est aux trois. Les cases de 32 seules auraient laissé passer le Prisme, le Dub et les ratés.
- Deux comptes, le plus grand décide : « d'ensemble » (éclairs simultanés, la règle à la lettre) et « sur place » (les mêmes cases, même décalées : plus sévère que la règle).

L'outil donne la bonne réponse sur ses 17 films d'essai, aux trois tailles.

## 2. Les commandes

```bash
. ~/Documents/Codex/2026-12-20/j/work/shaders/montage-lots/trips/lots/socle2/source/ferro/essai/trip/outils/env.sh
bash $S/outils/eclairs.sh [sortie] [films]        # filme et mesure tout, quatre films à la fois : dix à vingt minutes
$O/mesurer --eclairs <dossier d'images> --images <préfixe>   # un film déjà fait ; code 3 : non conforme
$O/mesurer --eclairs-essais <dossier jetable>                # les films dont on connaît la réponse
```

Noms de films : `prisme dub enfer enfer-rates rates ouverture-penombre-fin`, avec `-musique`, `-confort`, `-habitue` (main plus rapide), `-s6` (départ à la section 6), `-plein` (taille du plein écran).

**Sans son, hors écran, l'image ne bat pas** (le battement reste à zéro) : tous les films d'avant l'ignoraient. `TRIP_FILM_MUSIQUE=1` mixe la vraie musique et la jette. C'est maintenant dans l'application elle-même ; il n'y a plus d'application de film à part.

## 3. Les films de la version 3412142

Pilote débutant, 60 images par seconde. Éclairs par seconde au pire ; « simultanés » : la règle à la lettre. Avec la musique, les verdicts et les comptes sont les mêmes à 0,5 près, mais un dépassement s'ajoute dans l'envol du Dub (section 4, point 6).

| Film | cases 32 / 16 / 8 | simultanés | Verdict |
|---|---|---|---|
| Prisme | 3,0 / 3,5 / 4,0 | 3,5 | **non conforme** |
| Dub | 3,0 / 3,0 / 4,0 | 4,0 | **non conforme** (couloir astral ; avec la musique, l'envol aussi) |
| Enfer | 2,5 / 3,0 / 2,5 | 3,0 | conforme, à la limite |
| Enfer avec ratés | 2,0 / 2,0 / 3,0 | 3,0 | conforme, à la limite |
| Partie « rates » | 3,0 / 5,0 / 5,0 | 5,0 | **non conforme** |
| Ouverture, pénombre, fin | 5,0 / 5,5 / 4,5 | 5,5 | **non conforme** (la fin seule) |
| Prisme, Confort | 4,0 / 4,5 / 5,0 | 5,0 | **non conforme** |
| Dub, Confort | 3,0 / 2,5 / 3,0 | 3,0 | conforme, à la limite |
| Enfer, Confort | 2,0 / 2,5 / 2,5 | 2,0 | conforme |
| Enfer avec ratés, Confort | 2,0 / 2,0 / 2,0 | 1,5 | conforme |
| « rates », Confort | 4,0 / 4,0 / 4,5 | 4,5 | **non conforme** |
| Ouverture, pénombre, fin, Confort | 2,0 / 2,0 / 2,5 | 2,0 | conforme |

- **Rouge saturé** : un éclair par seconde au pire, jamais au-dessus de la limite.
- **Plein écran** (3420 × 2214) : fin, 5,0 / 5,0 / 4,5 ; Enfer, huit premières secondes, 2,5 / 2,5 / 2,0. Mêmes instants, mêmes verdicts. Écart d'une case de 32 pixels : 5,8 % de la pleine lumière au plus pendant le jeu, 9,9 % sur la dernière image du panneau de fin (texte).
- **L'ancien chiffre** : en Enfer, « 245 % d'écart » vaut moins de 3 % de la pleine lumière ; avec ratés, « 541 % » vaut au plus 6,2 %. Ce ne sont pas des éclairs.

## 4. Les dépassements de la version 3412142, leur cause, la correction

Chemins sous `source/ferro/essai/trip/`. Les corrections marquées « essayée » l'ont été sur des copies jetables, puis mesurées aux trois tailles. Par ordre d'urgence :

1. **La fin**, de 10,0 à 12,7 s du film (presque toute la phase de 2 s) : 5,5 par seconde, 96 % de l'image touchée. Cause : les brins clairs de la corde qui filent sur le noir, `Astral.metal`, `astS_sGaine` (l. 534, lumière l. 557), posés par `astralFin` (l. 1493).
   Correction essayée : multiplier `gaine.rgb` par 0,5 (l. 1493) donne 3,0, tout juste ; **0,35 donne 2,0 en simultanés** : à prendre.
2. **Prisme en Confort, l'envol**, de 21,5 à 29,3 s (et de 39,3 à 47,8 s dans « rates ») : 5,0 par seconde, 97 % de l'image. Cause : en Confort le couloir reste dessiné et défile à 20 m/s, avec ses nappes de couleur (`Prisme.metal`, `prismeFaisceaux` l. 80, ajoutées l. 176) et ses dalles. Vitesse : `JeuTrip.hpp` l. 38, `kVolPrisme` = 2000, lue par `PartieTrip.inl` l. 123.
   Correction essayée : **vitesse à 1000 en Confort**, plus aucun dépassement dans ce passage. Baisser les couleurs de moitié ne suffit pas (3,5).
3. **Anneaux d'impact sur les murs**, couloir astral : 5,0 par seconde de 54,6 à 56,7 s dans « rates », 4,0 de 43,4 à 46,2 s dans le Dub. Cause : trois anneaux en relief par choc, sur une paroi rose et claire, `moteur/Jeu.metal` `reliefParoi` (l. 99), force `Trip.metal` l. 158, `kTripOndeImpact` = 0,22.
   Correction essayée sur « rates » : 0,10 donne 3,5 ; **0,05 supprime le dépassement**. Non rejouée sur le Dub, où la vitre du joueur compte aussi (3,5 sans elle).
4. **Prisme, les quatre vitres**, de 21,7 à 24,0 s et de 27,8 à 29,9 s dans « rates » : 4,0 par seconde. Cause : quatre cadres clairs qui bougent avec la main, `DessinTrip.hpp` l. 60 à 77, `JeuTrip.hpp` l. 52, `kClarteJumelle` = 0,55.
   Correction essayée : **0,25** donne 3,0 sur les trente premières secondes.
5. **Prisme, l'envol** : 4,0 sur place, 3,5 en simultanés, de 19 à 26 s ; 4,5 dans « rates ». Causes : la rosace qui grandit trop vite et passe sur nous, `Prisme.metal` l. 457 (`72.f*envol*envol`) ; la chute dans la fleur, l. 377 (`6.6f*envol`) ; à l'entrée, la vitre et la boule par-dessus.
   Correction essayée, vitre effacée : **36 et 4,6** donnent 2,5. **Avec la vitre, il reste 3,5 à 4,0 pendant l'entrée (19,0 à 22,7 s), et je n'ai pas trouvé la correction** : jumelles à 0,25, crête de l'onde affaiblie, cadre et verre de la vitre à 0,4 ne suffisent pas. Même reste en Confort (18,9 à 21,2 s). Piste non essayée : effacer les vitres plus tôt, ou retarder la rosace d'une demi-seconde.
6. **Dub, l'envol, seulement avec la musique**, de 24,8 à 36,5 s : 4,0 sur place (2,0 en simultanés), un tiers de l'image, en bas. Cause : la houle de basse soulève la mer de nuages à chaque temps, et leur relief change d'ombre, `Dub.metal` `dubHoule` (l. 685), hauteur `88.f` dans `dubMer` et `dubMerFine` (l. 693 et 703).
   Correction essayée, avec la musique : **44 au lieu de 88** donne 3,0 (30 donne 3,0 aussi, avec 2,0 en simultanés).
7. **Prisme, le retour**, de 26,4 à 29,7 s : 4,0, sur place seulement (2,5 en simultanés) ; dans « rates », 3,5 en simultanés. Cause : les cristaux qui défilent encore vite (`kVolPrisme`) pendant que l'onde les défait.
   Correction essayée : `kVolPrisme` à 700 supprime le dépassement dans Prisme ; 1200 ne suffit pas (3,5).

Les corrections n'ont pas été essayées toutes ensemble : refaire `eclairs.sh` après les avoir posées.

## 5. Ce qui s'approche de la limite

- **La vitre qui traverse l'image**, partout : 2 à 3 par seconde. Son cadre clair fait monter puis descendre chaque point qu'il croise. Un joueur qui secoue la souris fera plus que le pilote : non mesuré.
- **Enfer** : 3,0 à 11,8 s (vitre, boule lanterne et onde du renvoi) ; sans la vitre, 2,0. Le raté est un seul noir, donc un seul éclair.
- **Ouverture** : 2,5 vers 3,9 s, quand le couloir se forme.

## 6. Le battement de la musique (140 par minute, 2,33 par seconde)

Mesuré en comparant la même partie avec et sans musique, image par image. À 2,33 (ou 1,17) par seconde il reste seul sous la limite ; il ne la fait dépasser que dans l'envol du Dub, où il s'ajoute au relief des nuages.

| Où | Image entière, au plus | Une case de 32 pixels, au plus | D'où il vient |
|---|---|---|---|
| Dub, envol (un temps sur deux, 1,17 par seconde) | **3,4 %** | **56 %** | la houle de la mer de nuages, `Dub.metal` `dubHoule` l. 685, lueur l. 827 |
| Dub, niveau 4,5 | 1,0 % | 23 % | la même mer vue par le fond |
| Dub, niveaux 1 à 4 | 0,3 % | 6 % | enceintes et membranes, `Dub.metal` l. 184, 468, 546 |
| Prisme, envol | 0,9 % | 1,6 % | respiration de la fleur, `Prisme.metal`, `.975f+.025f*cos` |
| Prisme, niveau 4,5 | 0,3 % | 14 % | arêtes qui bougent un peu, `prismeRelief` l. 260 |
| Couloir astral, pénombre | 0,1 % | 4 % | `moteur/Jeu.metal` `battement` l. 95 |
| Enfer, dès le niveau 2 | 0 | 0 | l'image ne bat pas avec la musique |
| Confort | 0 | 0 | coupé dans le code (lu, pas filmé avec musique) |

## 7. Ce qui n'est pas vérifié

- Une seule partie par film, pilote débutant (pilote parfait pour les ratés d'Enfer et la fin), départ à la section 1. Pas d'autre section, ni de main plus rapide.
- Les rayures régulières (autre risque connu) ne sont pas contrôlées, ni l'écran réel du joueur : sa luminosité et sa distance comptent.
- Trois images manquent dans le fondu du panneau de fin.

Preuves : `photos/revue-4/eclairs/eclairs.txt` (tous les chiffres) et `photos/revue-4/eclairs/moments/` (huit images par pire moment, la zone entourée en jaune).
