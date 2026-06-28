# The Light Corridor (Infogrames, 1990) — RÉFÉRENCE pour clone fidèle

> Établie par recherche multi-sources (Wikipedia, MobyGames, Amiga Reviews, ST Format, Lemon Amiga,
> longplays YouTube) + analyse des captures originales fournies par David (cf `reference_captures_original/`).
> Statut : faits cross-sourcés = sûrs ; couleurs/géométrie pixel = approximatifs (à affiner sur longplay).

## Concept
The Light Corridor = on lance une **bille** dans un **couloir 3D qui file dans l'écran**, on **avance**
à son rythme, et on **intercepte la bille au retour** avec une **raquette translucide** dans le plan de
section. Rater la bille = perdre une vie. But : atteindre la fin du couloir (« Ultimate Light »).
**C'est un jeu de TIMING et de FRANCHISSEMENT D'OUVERTURES**, mêlé à du squash/casse-brique.

## Faits sûrs (mécaniques)
- **50 niveaux**, **tunnel continu** qui défile (pas d'écrans séparés).
- **La couleur du corridor change tous les 4 niveaux** = repère de progression. **Mini-défi tous les 4 niveaux**.
- **3 vies.** À la perte : reprise au point d'arrêt, **bille ré-attachée à la raquette**. Codes de continue par stage.
- **Avance PILOTÉE par le joueur** : on avance dans le couloir pendant le vol de la bille, on peut **stopper/repartir** à volonté pour s'aligner.
- **Raquette TRANSLUCIDE** (cadre carré fin) dans le plan de section, à la souris ; ne masque pas la bille.
- **2 vitesses de lancer** : clic gauche = lent/sûr, clic droit = rapide/risqué. Bille = **bille MÉTAL brillante** (highlight blanc fixe).
- **Obstacles = murs pleine-section avec OUVERTURE à franchir** (bille + raquette). ~**32 variantes** :
  - murs partiels (ouverture collée à un bord, jamais un trou flottant central)
  - **ouvertures variables en taille** (iris qui se ferme/ouvre) et **mobiles** (qui coulissent)
  - **murs multi-plaques** (grille de plaques qui apparaissent/disparaissent)
  - **portes ascenseur** (s'ouvrent/ferment verticalement)
  - **murs qui suivent/miroir la raquette**
  - **murs qui claquent** (timing)
  - **barrières électriques** (foudre zig-zag)
- **PADDLE ENNEMI** : une **2e raquette adverse** apparaît quelques secondes et **te renvoie la bille** (difficulté).
- **Power-ups = formes 3D wireframe flottantes**, prises en passant la raquette dedans : raquette aimantée/catch, plus grande, plus petite (malus), vie/bille extra, 2e raquette à mouvement aléatoire.
- **Éditeur de niveaux** inclus.
- 2 défauts d'époque : bille qui disparaît dans le noir au loin ; murs parfois trop près (réaction impossible).

## Visuel (consensus)
- **Section CARRÉE**, **point de fuite central** unique, forte perspective « dans l'écran ».
- **4 parois PLEINES flat-shaded, 1 couleur unie par segment**, légèrement assombries vers le loin (profondeur).
- **Sol + plafond plus FONCÉS** que les parois latérales.
- Seul linework : **4 arêtes diagonales** + **lignes de jointure de segments (anneaux) BLANCHES**.
- **Fond NOIR** partout. **Ouverture à franchir = rectangle NOIR** dans le mur plein.
- **Palette ~16-256 couleurs Amiga, camaïeu mono par thème** ; change tous les 4 niveaux.
- **HUD bas** : bandeau noir + **billes métalliques = vies** à gauche + **chiffres LED rouges 7-segments** à droite.
- À ÉVITER : tunnel rond, grille/damier sur parois, textures, gradients modernes, fog volumétrique, glow/bloom néon, palettes multicolores riches.

## Extensions Ricochey assumées (voulues par David, au-delà du strict original)
- Palette étendue **256 couleurs qui cyclent** tous les 4 niveaux.
- **Passages thémés** (disco / glace / inferno / casino / tempête / void) avec **décor animé** sur les murs + ambiances lumineuses (disco/strobe/pulse/dark).
- **Briques cassables à la Arkanoid** (couleurs disco qui défilent) en plus des murs à franchir.
- Bille **plus rapide** (façon flipper) + **boost** réel.
- **Juice** moderne : trail, squash&stretch raquette, hit-stop, combos, near-miss/frôlement, FX vitesse.
