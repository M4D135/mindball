J’ai lu entièrement [CONVERSATION_LOG.md](/Users/david/Projets/RICOCHEY_PACK/docs/CONVERSATION_LOG.md) et [MASTER_RICOCHEY.md](/Users/david/Projets/RICOCHEY_PACK/docs/MASTER_RICOCHEY.md). Voici la distillation fidèle.

**1. Préférences Fortes De David**

- **Fidélité Light Corridor avant tout.** David revient sans cesse à l’original, avec impatience quand l’assistant improvise : “le level design reprend exactement le meme que le jeu oroginal ! je te lài dit 50 fois”, “regarde le ce putain de jeu original”, “on doit revenir à la version qu'on avait qui clone bien l'original”.
- **Pas de rendu moderne qui trahit l’Amiga.** Les effets premium ont été rejetés quand ils lavent la profondeur : le glow/Forward+/ciel/SDFGI “ont lavé le couloir en bleu clair uniforme”. À éviter : glow/bloom néon, reflets temps réel web, tunnel rond, damier, grille longitudinale sur parois pleines.
- **Parois pleines, couleur unie, profondeur.** Le couloir doit être pseudo-3D solide : grandes parois pleines, 4 arêtes, anneaux espacés, sol/plafond plus foncés. David corrige explicitement : “ce quadrillage c pas comme l'original”, puis la règle devient : grille seulement sur certains murs dynamiques, pas sur le couloir.
- **Murs lisibles et opaques.** Dès le début : “pas ou tres peu de murs translucides, que du opaque sinon c trop facile”. Ensuite : murs pleins, trou noir rectangulaire, pas de cadres néon vides, pas d’aplat fluo, pas de “portes de merde”.
- **Pas de mur-fenêtre statique, mais garder les idées riches.** David dit “y'a aucn mur avec fenetre dans le jeu original mais bon”, puis précise que “les fenetre variables en tailles et mobiles par contre c'est une bonne idée”. Décision finale : les murs statiques ne doivent pas être des fenêtres flottantes ; les fenêtres mobiles/variables sont conservées.
- **Performance non négociable.** “c de la 3d amiga des année 90 et ca rame c pas possible”, “fes lags en pagaille”, “c lent”, “ça lag encore, c mou”. Le jeu doit tourner fluide, surtout mobile/web.
- **Tactile strict.** Gros fil récurrent : au relâchement la raquette ne doit jamais bouger. Verbatim : “toujours bugge le tactile quand je relache la raquette ne doit pas bouger !”, “en tactile quand je lache la raquette, elle bouge !”. Contrôle attendu : drag relatif, pas de téléport, gel au relâchement.
- **Vitesse arcade.** David demande “boule bien plus rapide comme dans un flipper” et “un vrai boost”. Les constantes finales reflètent ça : balle rapide, boost fort.
- **Écran titre et musique.** Il ne veut pas perdre l’écran titre : “on a plus d’ecran titre, corrige restaure ameliore”. Plus tard : “musique = écran titre UNIQUEMENT” devient la règle : musique au titre, SFX en jeu.
- **Visibilité de version/cache.** Le cache iPhone/VPS l’a fortement agacé : “t’as rien fait”, “pas la bonne version”. Règle pratique : afficher la version en gros et utiliser cache-bust/headers corrects.

Note de fidélité : les formulations “raquette divisée par 2” et “sections 3x plus longues” ne sont pas présentes telles quelles dans les deux fichiers fournis ; je ne les traite donc pas comme décisions établies.

**2. Décisions Prises Et Pourquoi**

- **Pivot final : retour à la version committée 2D** `git HEAD aa9412b`, scène `main.tscn`, car c’était “le bon clone profond”. Tout le travail 3D/natif/streaming est sauvegardé dans `git stash@{0}`.
- **Phase actuelle : maquette web 2D riche et fidèle**, puis **pack iOS complet**, puis David fait la version iOS moteur 3D. Dernier message du log : “je go ios only donne toutes les infos dans le pack, tout la conversation etc”.
- **Look final maquette : pseudo-3D solide façon Amiga**, pas raycasting littéral. Pourquoi : Light Corridor est un couloir vu de face ; le rendu `_draw` en projection perspective est léger, fidèle et tourne partout.
- **Palette 256 qui cycle tous les 4 niveaux.** David voulait “plus de couleurs 256 qui bouclent” ; c’est gardé.
- **Constantes de gameplay sûres :** `START_LIVES=3`, `INITIAL_VZ=1500`, `MAX_VZ=3400`, `FAST_FACTOR=2.8`. Pourquoi : original plus arcade, 3 vies, balle “pinball”, boost réel.
- **Multitouch final :** 1 tap lancer, 1 doigt maintenu raquette en relatif, 2 doigts avancer, 3 boost ; anti-souris fantôme ; raquette centrée en ready. Pourquoi : rendre mobile jouable.
- **Murs statiques :** panneaux pleins opaques, trou noir rectangulaire, liseré blanc, edge-snap pour éviter les fenêtres flottantes.
- **Murs dynamiques/fenêtres mobiles :** conservés, car David les valide comme enrichissement.
- **Éléments déjà aimés à garder :** disco/strobe/pulse, sols thémés, briques cassables Arkanoid, fenêtres variables/mobiles.
- **Tests/golden :** `./run-tests.sh` doit rester vert ; si génération touchée, régénérer le golden. Pourquoi : éviter de recasser le cœur déterministe.

**3. Essayé Puis Rejeté**

- **3D web premium / Forward+ / reflets / glow / SDFGI.** Essayé longuement, rejeté pour web/mobile : lag, rendu lavé, profondeur perdue.
- **Streaming premium Sunshine/Tailscale/Moonlight.** Installé, tenté, bloqué par PC pro, headless, latence relais ; ensuite nettoyé.
- **Unreal.** Écarté : pas d’export web officiel UE5, trop lourd, réécriture inutile.
- **Damier sur murs/parois.** Essayé puis retiré : pas fidèle à la capture retenue.
- **Grille longitudinale sur parois.** Essayée puis rejetée : la grille est pour murs dynamiques, pas parois pleines.
- **Tous les murs dynamiques.** Rejeté : David demande un mix ; statiques solides, dynamiques spécifiques.
- **Noyau lumineux/cible au point de fuite.** Ajouté puis rejeté comme “cible” moche.
- **Pré-génération 100 niveaux en 3D.** Essayée contre les saccades, puis rejetée car gros tableaux parcourus et lag.
- **Tactile absolu 1:1.** Essayé, rejeté car téléporte la raquette. Retour au relatif qui gèle au relâchement.
- **Suppression pure du casse-briques.** Voulue au nom de l’original, puis requalifiée : David veut garder des “murs cassables à la arkanoid” comme richesse de maquette.

**4. Contradictions / Fils Non Résolus**

- **Original strict vs enrichissement.** L’original n’a pas certaines mécaniques, mais David veut quand même fenêtres variables, murs mobiles, briques Arkanoid, multi-cartes, paddle ennemi. Résolution implicite : look fidèle, gameplay enrichi.
- **Web droppé puis restauré.** À un moment “web droppé”, puis pivot final : web 2D sert de maquette. Dernier message pousse encore plus vers “iOS only” pour le pack.
- **3D voulue puis rejetée comme état courant.** La 3D reste utile comme objectif iOS, mais pas comme base actuelle dans le repo actif.
- **Musique en jeu vs titre.** Audio réactif en jeu a été essayé ; règle finale : musique titre seulement, SFX en jeu.
- **Multi-plaques avec collision réelle.** Tenté, cassait le bot ; à refaire proprement avec garde-fous si repris.
- **Tactile final non confirmé par David après la dernière base 2D.** C’est une zone sensible à retester en vrai mobile.

**5. TODO Explicites À La Fin**

- Mettre **toute la conversation** dans le pack : “donne toutes les infos dans le pack, tout la conversation etc”.
- Finaliser/mettre à jour le **pack iOS only** sur le Bureau avec projet, specs, assets, captures, design doc, décisions, conversation log.
- Backlog maquette encore actif dans `MASTER_RICOCHEY.md` : murs multi-cartes, paddle ennemi, HUD LED rouge 7-seg, puis pack iOS Bureau.
- Anciennes pistes encore utiles pour design iOS : portes ascenseur H/V, boss qui bouge, vraie collision multi-plaques, annonce STAGE, config touches, page titre soignée.

**Les 10 Règles D’Or De David**

1. Clone d’abord **The Light Corridor**, n’invente pas avant d’avoir regardé les captures.
2. Garde des **parois pleines couleur unie**, pas de grille longitudinale sur le couloir.
3. Mets la **grille blanche seulement sur les murs dynamiques**.
4. Fais des **murs opaques, solides, lisibles**, avec trou noir net.
5. Ne lave pas l’image avec du glow, du ciel, du fog ou du HDR moderne.
6. Le jeu doit être **fluide** : une “3D Amiga” ne doit jamais ramer.
7. La raquette tactile **ne bouge jamais au relâchement**.
8. La balle doit être **rapide façon flipper** et le boost doit être réel.
9. La musique est pour **l’écran titre seulement** ; en jeu, SFX.
10. Toute grosse décision doit être testée, visible, versionnée, et ne pas casser le clone profond.

**Tâches Restantes**

1. Ajouter tout le `CONVERSATION_LOG.md` au pack iOS.
2. Compléter le pack iOS only sur `~/Bureau/RICOCHEY_PACK/`.
3. Spécifier/coder les murs multi-cartes.
4. Spécifier/coder le paddle ennemi temporaire.
5. Ajouter/finir le HUD LED rouge 7-seg si non finalisé sur la base active.
6. Documenter pour iOS 3D : rendu fidèle, contrôles, constantes, pièges rejetés.
7. Retester mobile : tactile, vitesse, boost, version/cache.