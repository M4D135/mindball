# Contrôle des éclairs de Trip (épilepsie photosensible)

## Préversion locale 0.4.42 · build 67

**Les 174 films contrôlés sur Mac respectent le seuil de l’outil aux trois échelles.** Le maximum hors Confort atteint exactement la limite de trois éclairs par seconde sur `matin-c0`. La mesure porte sur 560 040 images du jeu, à 60 images par seconde, en 1 024 × 662. Le tableau donne les maxima par seconde. Chaque colonne peut correspondre à un film différent.

| Mode | Films | Images | Cases de 32 px | 16 px | 8 px | Simultanés |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Hors Confort | 109 | 353 940 | 2,0 | 2,0 | 3,0 | 2,5 |
| Confort | 65 | 206 100 | 1,5 | 1,5 | 2,0 | 1,5 |

Les quatorze lots comprennent dix ouvertures, dix matins, seize passages en salle, vingt-deux duels, quarante-huit films de bonus, trente-trois parcours dans les lieux, dix variantes et vingt-cinq essais de mouvement, de rythme et de ratés. Les films de bonus couvrent les seize familles à trois reprises. Les 256 images fixes du guide sont un contrôle graphique distinct.

Une première campagne a relevé des dépassements, notamment en déplaçant la raquette très vite. Le rendu atténue désormais les variations de luminosité répétées. Les mesures finales gardent les mêmes seuils. Les prises trop courtes du matin s’arrêtaient avant l’aube ou la montraient trop peu. Le pilote du build 67 l’atteint vers 179,13 s et 199,38 s en Confort. La prise commence à 154 s, avec une durée de simulation demandée de 192 s ou 218 s. La salle 16 dispose de 83 s. Les journaux vérifient que le sujet demandé apparaît suffisamment longtemps.

La campagne du 28 décembre 2026 a utilisé l’application extraite du ZIP Mac, avec `ENSEMBLE=2` et `CASES=1`. Les fichiers de mesure contiennent les moyennes linéaires des cases. Les 174 journaux et comptes rendus ont été relus et rapprochés du même paquet.

**Limites.** La mesure ne couvre ni toutes les combinaisons en mouvement, ni les écrans réels, ni la version Windows, ni la vidéo de présentation. Les écarts entre cartes graphiques font l’objet d’une comparaison d’images fixes. La CI distante du build 67 n’a pas été lancée. Ces résultats techniques ne constituent pas une garantie pour les personnes photosensibles.

**Ce que ces films ne disent pas** : ils sont joués par des robots, une minute ou deux par lieu, par gardien ou par salle. Une partie réelle peut faire autre chose. Et une personne très sensible peut réagir sous la limite.

**On ne promet donc à personne que le garde-fou ou le mode Confort protège.** Ils réduisent les éclairs, rien de plus. Une personne sensible ne doit pas jouer sans avis médical. L'écran d'avertissement le dit au premier lancement.

Ce contrôle ne remplace ni un appareil d'analyse agréé ni un avis médical. La règle est écrite de mémoire, sans réseau.

## Archives des versions 0.2.0 et 0.2.1

**Version 0.2.0, 26 décembre 2026 : les 143 films du contrôle sont conformes**, main débutante, main rapide et souris secouée, avec et sans Confort. Le pire est à 3,0 éclairs par seconde, 2,5 en Confort ; la limite est à 3,0.

**La 0.2.1 ne change que le nom du jeu** : mêmes règles, mêmes nuanceurs. Ces résultats valent aussi pour elle.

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

## La règle appliquée

WCAG 2.3.1. Texte complet et simplifications en tête de `source/ferro/essai/trip/outils/eclairs.hpp`.

- Éclair : deux changements opposés d'au moins 10 % de la pleine lumière, l'état sombre sous 0,80 (luminance relative, valeurs linéaires). Éclair rouge : pareil avec un rouge saturé.
- Limite : trois éclairs dans une même seconde. Au septième changement, c'est non.
- Surface : un quart d'un rectangle de 341 × 256 pixels, l'image ramenée à 1024 de large. **C'est 3,2 % de notre image** : une zone de 10 % d'un seul tenant est donc déjà interdite.
- Trois tailles de case, 32, 16 et 8 pixels. Un film est conforme s'il l'est aux trois.
- Deux comptes, le plus grand décide : « d'ensemble » (éclairs simultanés, la règle à la lettre) et « sur place » (les mêmes cases, même décalées : plus sévère que la règle).

L'outil donne la bonne réponse sur ses 17 films d'essai, aux trois tailles.

## Refaire les mesures

```bash
. source/ferro/essai/trip/outils/env.sh
construire                                                   # l'application, dans travail/
bash $S/outils/eclairs.sh [sortie] [films]                   # filme et mesure, quatre films à la fois
$O/mesurer --eclairs <dossier d'images> --images <préfixe>   # un film déjà fait ; code 3 : non conforme
$O/mesurer --eclairs-essais <dossier jetable>                # les films dont on connaît la réponse
```

Noms de films : `prisme dub enfer enfer-rates rates ouverture-penombre-fin`, avec `-musique`, `-confort`, `-habitue` (main plus
rapide), `-s6` et `-s11` (départ à la section 6 ou 11), `-secoue3` et `-secoue4` (la main secoue la vitre, trois ou quatre
aller-retour par seconde), `-sans` (sans le garde-fou) et `-plein` (taille du plein écran). Tous les suffixes sont en tête de
`source/ferro/essai/trip/outils/filmer.sh`. Sans liste, compter une demi-heure et 20 Go de place, rendus à la fin.

## Ce qui n'est pas vérifié

- Les parties d'un vrai joueur : il peut bouger autrement que les robots, plus vite ou plus longtemps.
- Les départs autres que les sections 1, 6 et 11.
- Les rayures régulières, un autre risque connu.
- L'écran réel : sa luminosité et sa distance comptent.
