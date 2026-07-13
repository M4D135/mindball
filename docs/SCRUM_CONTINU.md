# Ricochey — Scrum continu web-first

## Vision produit

Ricochey devient d'abord une maquette web jouable, mesurable et partageable. La même base Godot doit ensuite produire les versions commerciales macOS, iOS, Windows et Linux sans fork de gameplay.

## Règles permanentes

- Le cœur déterministe (`source/godot/core/`) reste commun à toutes les plateformes.
- La génération et les goldens ne changent que sur décision de game design explicite.
- Chaque incrément passe les tests Godot, un export Web et une vérification visuelle desktop + mobile.
- Le Web sert de laboratoire ; les builds natifs existants ne sont pas remplacés avant validation.
- Les commandes, réglages, sauvegardes et niveaux utilisent des contrats portables, sans logique spécifique cachée dans le rendu.
- Une fonctionnalité n'est « terminée » que si elle est jouable, documentée, testée et réversible.

## Definition of Done

1. Aucun échec dans `source/godot/run-tests.sh`.
2. Aucun avertissement de syntaxe ajouté et `git diff --check` propre.
3. Export Web local démarrable sans service externe.
4. Vérification visuelle en 1280×720, 390×844 et 844×390.
5. Contrôles souris/clavier et tactiles non régressés.
6. Réglages persistants et valeurs par défaut sûres.
7. Backlog et journal de sprint mis à jour.

## Sprint 1 — Mobile-first et accessibilité

Objectif : rendre la première minute naturelle sur téléphone sans casser le mode arcade historique.

- [x] Mode tactile NORMAL par défaut : un doigt vise, deux avancent, trois boostent.
- [x] Mode tactile 1 DOIGT : le contact maintenu dirige et avance, le relâchement stoppe sans dérive.
- [x] Boost impulsionnel par bouton ou double tap.
- [x] Bouton pause/reprise visible sur tactile.
- [x] Choix NORMAL / 1 DOIGT conservé dans Options et persisté avec migration de version.
- [x] Réglage FX CONFORT : stroboscope neutralisé, shake/flash/FOV/particules réduits.
- [x] Persistance locale des commandes et effets.
- [x] Tutoriel et aide en jeu adaptés au mode choisi.
- [x] Contrat tactile isolé et testé dans `platform/mobile_controls.gd`.
- [x] Export Web et matrice visuelle finale du sprint.
- [ ] Playtest humain iPhone/iPad de 10 minutes.

### Revue du 10 juillet 2026

- Export Web release généré et démarré localement.
- Desktop 1280×720 : contrôles tactiles absents, rendu et menu Options vérifiés.
- Mobile 390×844 : lancement au toucher, arrêt sans contact, maintien pour avancer, Boost, pause et reprise vérifiés.
- Mobile 844×390 : accueil, titre, gameplay et pause vérifiés sans débordement.
- Cibles tactiles de jeu portées à 44 px minimum en petit écran.
- Prochaine boucle : playtest sur appareil réel, mesure de la première minute, puis tutoriel jouable en trois séquences.

## Sprint 2 — Première minute et contrôles desktop

Objectif : apprendre Ricochey en jouant et rendre le format du tunnel contrôlable sur ordinateur.

- [x] Tutoriel jouable en trois défis : lancer, viser, booster.
- [x] Coaching contextuel, progression 1/3 à 3/3 et écran de réussite/reprise.
- [x] Agrégats locaux de tutoriel et de première minute, sans identifiant ni envoi réseau.
- [x] Sauvegarde atomique des métriques et récupération après fichier corrompu.
- [x] Bouton WIDE/PORTRAIT visible sur Web desktop, macOS, Windows et Linux.
- [x] Sélecteur disponible au titre et pendant une partie, choix mémorisé localement.
- [x] Rotation automatique conservée sur téléphone/tablette, sans faux bouton inactif.
- [x] Contrôles desktop unifiés : Q avance, S boost, D change la vue.
- [x] Export Web build 127 et validation visuelle desktop/mobile.
- [ ] Playtest humain de la première minute sur iPhone/iPad et ordinateur.

### Revue du 10 juillet 2026

- Desktop 1280×720 : bouton et touche D validés au titre, en attente de lancer et en pleine action.
- Passage WIDE→PORTRAIT : monde, collisions, raquette et HUD recalculés sans redémarrer la partie.
- Mobile 390×844 : mode NORMAL, tutoriel 3/3 terminé et écran « PRÊT ! » validé.
- Mapping Q/S/D reporté dans le jeu, l'aide Web et la documentation.
- 24 tests headless, export release et démarrage de scène inclus dans la Definition of Done.
- Prochaine boucle : contraste danger/bonus, daltonisme et taille du HUD.

## Sprint 3 — Lisibilité et accessibilité visuelle

Objectif : ne jamais faire dépendre une information de gameplay de la seule distinction rouge/vert.

- [x] Palette STANDARD / DALTONIENNE dans Options.
- [x] Danger orange en mode assisté : ennemi, aimants, perte de vie et actions critiques.
- [x] Palette de bonus bleu/orange/jaune/magenta à luminance renforcée.
- [x] Rune géométrique propre à chacun des douze types de bonus, visible dans les deux palettes.
- [x] Taille HUD 100 % / 124 % pour stage, temps, score, combo et vies.
- [x] Réglages persistants et arguments QA `--daltonien`, `--hud-large`.
- [x] Panneau Options validé en 1280×720 et 390×844.
- [x] Chronomètre attract suspendu tant que la page Web ou un panneau est ouvert.
- [x] Export Web build 128 et contrat headless dédié.
- [ ] Validation humaine avec filtres protanopie/deutéranopie/tritanopie sur appareils réels.

### Revue du 10 juillet 2026

- Le mode assisté reste fidèle au néon, mais donne au danger une signature orange stable.
- Les bonus ne reposent plus sur leur couleur : plus, carré, doubles traits, croix, flèches et chevrons les différencient.
- Le HUD 124 % reste dans les safe areas en portrait et en wide.
- La page peut être lue plus de dix secondes sans lancer une démo cachée derrière elle.
- 25 tests headless documentés ; capture Metal et QA Web responsive validées.
- Prochaine boucle : reprise instantanée, sauvegarde de run et crash recovery.

## Sprint 4 — Reprise de run et progression persistante

Objectif : une fermeture d'onglet, une mise en veille mobile ou un crash ne doit plus effacer les stages déjà validés ni doubler une récompense.

- [x] Profil `Progression` réellement raccordé au runtime 3D Web/iOS/macOS/Windows/Linux.
- [x] Difficulté persistée dans le profil et rechargée au démarrage.
- [x] Checkpoint au début du dernier stage validé, avec score, vies, murs et continues.
- [x] Perte de vie persistée sans sauvegarder les points d'un demi-stage, pour éviter le save-scumming.
- [x] Écriture atomique `.tmp` + backup `.bak` et récupération après JSON corrompu.
- [x] Journal terminal et `lastRunId` : XP/éclats crédités une seule fois même après interruption pendant la sauvegarde.
- [x] Boutons distincts `REPRENDRE Sx` et `NOUVELLE`, adaptés en `REPRISE Sx` sur petit écran.
- [x] Niveau de profil, record et éclats visibles au titre ; gains affichés au game over.
- [x] Export Web build 129 et contrat headless dédié.
- [ ] Test réel « tuer l'app puis relancer » sur iPhone/iPad, macOS et Windows.

### Revue du 10 juillet 2026

- Desktop 1280×720 : création du checkpoint, retour titre, rechargement complet et reprise vérifiés dans le navigateur.
- Mobile 390×844 : boutons Reprise/Nouvelle sans débordement ; le sélecteur D reste masqué en mode tactile réel.
- La reprise revient au début du stage validé : elle protège le temps du joueur sans restaurer arbitrairement un état au milieu d'un obstacle.
- Les continues ne recréditent que le score et les murs du nouveau segment, tout en conservant le record de stage absolu.
- 26 tests headless documentés ; profil, checkpoint, corruption, scène 3D et export release validés.
- Prochaine boucle : médailles de performance et carte de progression par chapitres.

## Sprint 5 — Médailles de performance

Objectif : donner un but de maîtrise après la découverte, sans énergie, achat de vies ni classement obligatoire.

- [x] Trois médailles par stage terminé : temps, précision et efficacité en ricochets.
- [x] Rangs Bronze/Argent/Or avec seuils purs, documentés et indépendants du framerate.
- [x] Une vie perdue plafonne les rangs à Argent ; deux pertes les plafonnent à Bronze.
- [x] Meilleur rang conservé séparément pour chaque axe : améliorer la vitesse ne peut pas effacer un ancien Or de précision.
- [x] Records compacts par mode et stage, normalisés contre les profils corrompus.
- [x] Meilleur score local séparé pour Official, IA 50, Infini et Mes Levels.
- [x] Toast lisible à chaque stage franchi et résumé Médailles/Chapitre/Best au titre.
- [x] Persistance immédiate au passage de stage et roundtrip de stockage testé.
- [x] Export Web build 130 et contrat headless dédié.
- [ ] Écran carte détaillé des 13 chapitres et des médailles de chaque stage.

### Revue du 10 juillet 2026

- Les trois axes évitent qu'une seule stratégie domine : aller vite, réussir des sauvetages au bord et limiter les échanges inutiles.
- Les seuils s'assouplissent légèrement avec le numéro de stage pour ne pas rendre l'Or impossible dans les niveaux tardifs.
- Le système récompense la maîtrise sans punir l'expérimentation : un stage terminé donne au minimum Bronze.
- Captures Metal wide/portrait : toast à deux lignes lisible sans masquer le stage, le temps ni le sélecteur D.
- Le sélecteur WIDE/PORTRAIT est réduit à un pictogramme `D › orientation` peu contrasté, tout en conservant une grande zone cliquable ; il reste masqué sur téléphone où la rotation est automatique.
- 27 tests headless documentés ; profils anciens migrés automatiquement avec zéro médaille et zéro meilleur score.
- Prochaine boucle : carte de campagne interactive par chapitres.

## Sprint 6 — Carte de campagne interactive

Objectif : rendre la progression de la campagne IA 50 compréhensible en un regard et permettre de rejouer sans friction, sur écran tactile comme au clavier.

- [x] Modèle pur 50 stages → 13 chapitres de quatre stages, avec dernier chapitre S49–50.
- [x] Chapitre courant fondé sur le prochain stage jouable ; tous les stages précédents restent rejouables.
- [x] Chemin en serpent lisible, cinq colonnes en wide et deux colonnes en portrait.
- [x] Trois points de médaille visibles pour chaque stage, barre et total par chapitre.
- [x] États distincts terminé, courant, accessible, sélectionné et verrouillé.
- [x] Bouton `CARTE` ajouté à l'accueil sans supprimer Tuto, Atelier ni Options.
- [x] Sélection tactile/souris et navigation clavier flèches, Entrée/Espace, Échap.
- [x] Action `JOUER Sx` bornée au prochain stage réellement accessible.
- [x] Export Web build 131, QA responsive et suite complète de 28 tests.
- [ ] Validation tactile réelle sur iPhone/iPad et navigation clavier sur Windows/Linux.

### Revue en cours du 10 juillet 2026

- Le chemin ne simule aucune attente : un chapitre se débloque uniquement parce que le joueur a progressé.
- Les médailles du mode choisi sont agrégées sans mélanger IA 50, Official et niveaux personnels.
- Le record du stage atteint reste distinct du dernier stage réellement terminé : perdre au stage 5 ne débloque jamais le stage 6.
- Infini affiche explicitement une carte sans fin ; un mode vide n'invente aucun faux stage.
- Capture Metal 430×932 : les 13 chapitres, verrous et actions tiennent sur un écran sans défilement.
- Web 1280×720 et 390×844 : sélection verrouillée, fermeture et lancement `JOUER S1` validés ; 28/28 tests verts.
- Prochaine boucle après validation : audit humain des dix premiers niveaux et courbe de difficulté.

## Sprint 7 — Pacing des dix premiers niveaux

Objectif : permettre à un nouveau joueur mobile de découvrir les dix premiers stages sans transformer les vies en péage ni supprimer la tension à l'intérieur d'un niveau.

- [x] Banc novice reproductible : latence de réaction, visée quantifiée, bruit déterministe et vitesse de raquette finie.
- [x] Audit statique des ouvertures, déplacements, obstacles, mouvements, hazards et bonus des niveaux 1–10.
- [x] Comparaison en isolation et en run continu, en portrait mobile et difficulté normale.
- [x] Récupération de deux vies après chaque stage 1–10 validé, puis une vie sur 11–20, plafonnée au socle de cinq.
- [x] Retour au minimum de cinq vies à chaque chapitre terminé ; les vies bonus au-dessus de cinq ne sont jamais retirées.
- [x] Aucune récupération automatique en mode Infini.
- [x] Niveau 7 : bouclier de sécurité placé sur la trajectoire avant le pic tardif.
- [x] Niveau 9 : dernière ouverture recentrée et légèrement élargie.
- [x] Garde-fous anti-coast, audit structurel des 50 niveaux et sweep honnête 1–10 conservés verts.
- [x] Export Web build 132, QA visuelle du toast de récupération et suite complète de 29 tests.
- [ ] Playtest humain chronométré sur au moins cinq nouveaux joueurs et deux appareils tactiles.

### Revue en cours du 10 juillet 2026

- Avant tuning, le pilote novice atteignait le game over au stage 4 en 84 s malgré des niveaux isolément franchissables.
- Après tuning, les profils novice léger et novice franchissent les dix stages d'une traite, avec quatre vies restantes au stage 11.
- Le profil de stress extrême échoue encore au stage 6 : le jeu conserve une exigence et trois continues, sans passage automatique.
- Les corrections ne modifient ni le golden procédural ni la logique d'Infini ; elles restent post-traitées et versionnées au-dessus du pack IA 50.
- Le replay officiel a été réenregistré sur 640/720 avec une piste propre par largeur : 50 stages et zéro perte à l'enregistrement comme au playback.
- Toast de chapitre validé en Metal et Web 1280×720 / 390×844, sans erreur navigateur ; 29/29 tests verts.
- Prochaine boucle : validation humaine, puis audio/haptique et profilage 60 fps.

## Sprint 8 — Son, vibrations et silence mobile

Objectif : donner au joueur le contrôle immédiat des retours sensoriels et préparer une app iOS correcte dans les lieux où le silence est attendu.

- [x] Bascule `SON OUI/NON` dans les options, avec arrêt immédiat de la musique et des SFX en cours.
- [x] Bascule `VIBRE OUI/NON` indépendante ; toute vibration mobile passe désormais par ce garde-fou.
- [x] Persistance des deux choix dans le profil et migration sûre des anciennes sauvegardes (`haptics=true` par défaut).
- [x] Raccourci desktop `M` pour couper/rétablir le son sans ouvrir les options.
- [x] Session iOS explicitement en catégorie `Ambient`, qui respecte l'interrupteur silencieux du téléphone.
- [x] Composition compacte corrigée pour les fenêtres PC/Mac très basses et le paysage 844×390.
- [x] Export Web build 133, QA wide/portrait/paysage, rechargement persistant et suite complète de 30 tests.
- [ ] Validation des vibrations et du commutateur silencieux sur deux iPhone physiques, puis réglage fin des intensités.

### Revue en cours du 10 juillet 2026

- Wide 1280×720 : les deux bascules sont visibles sans diluer les réglages visuels existants.
- Portrait 390×844 et paysage compact 844×390 : panneau entier à l'écran, cibles tactiles conservées et libellés lisibles.
- Les états `NON` survivent à un rechargement complet du build Web, puis peuvent être réactivés indépendamment.
- Un nouveau garde-fou couvre profil neuf, migration, corruption de types, roundtrip, coupure des voix audio et géométrie responsive.
- Prochaine boucle : profilage 60 fps et budget mémoire/GPU sur cible mobile d'entrée de gamme.

## Sprint 9 — Budget 60 fps et profil FLUIDE

Objectif : disposer d'une marge mesurable avant les builds iOS et éviter qu'un téléphone inconnu démarre avec le rendu le plus coûteux.

- [x] Banc de rendu reproductible sur la vraie scène 3D, stage 8, avec warmup, p95/p99, draw calls, primitives et mémoire.
- [x] Neuf `ImmediateMesh` persistants remplacent neuf créations de ressources par frame.
- [x] Sphère chrome FLUIDE allégée de 96×48 à 32×16 segments ; QUALITÉ reste inchangée.
- [x] Web tactile/iOS/Android inconnus démarrent prudemment en FLUIDE ; appareils haut de gamme reconnus et desktop gardent QUALITÉ.
- [x] Libellés mobiles `FLUIDE / QUALITÉ`, choix manuel prioritaire et persistant.
- [x] Budget automatique : p99 ≤ 20 ms, draw calls ≤ 70, FLUIDE ≤ 6 000 primitives et ≤ 200 Mo vidéo.
- [x] Export Web build 134, QA 390×844 tactile (`D` masqué, FLUIDE sélectionné) et suite complète de 32 tests.
- [ ] Profilage Xcode Instruments sur iPhone d'entrée de gamme et test thermique de 15 minutes.

### Revue en cours du 10 juillet 2026

- En 1280×720 FLUIDE, les primitives passent d'environ 13 532 à 5 210 (−61,5 %) et le p99 de 18,06 à 16,67 ms.
- Le profil FLUIDE conserve environ 186 Mo vidéo contre 253 Mo en QUALITÉ sur le scénario desktop de référence.
- En 390×844 FLUIDE : 116,8 fps de marge sur Mac M5, p99 11,46 ms, 61 draw calls, 5 127 primitives et 165,47 Mo vidéo ; budget vert.
- Les chiffres Mac servent de comparaison avant/après, pas de certification iPhone. La validation physique reste obligatoire.
- Prochaine boucle : packaging natif reproductible et audit des presets/signatures/entitlements.

## Sprint 10 — Packaging natif reproductible

Objectif : prouver que la même révision Web produit de vrais binaires iOS, macOS, Windows et Linux, tout en séparant clairement compilation technique et publication signée.

- [x] Pipeline unique `build-native.sh` avec cibles séparées et mode `all`.
- [x] Presets de Release contrôlés par un test headless dédié.
- [x] Projet iOS App Store : équipe correcte, iOS 16, iPhone+iPad, A12 minimum et arm64.
- [x] Nettoyage automatique des permissions caméra/micro/photos vides avant compilation Xcode.
- [x] Compilation iOS Release arm64 sans signature validée par Xcode.
- [x] App macOS universelle arm64/x86_64 exportée, signature ad hoc vérifiée et démarrage headless réussi.
- [x] Binaires Linux ELF x86_64 et Windows PE32+ x86_64 contrôlés.
- [x] PCK Windows séparé, archives desktop propres et sommes SHA-256 générées.
- [x] Documentation iOS et audit de distribution remis au niveau du code réel.
- [x] Suite complète portée à 33 tests headless.
- [ ] Certificats de distribution, notarisation, TestFlight et essais sur appareils réels.

### Revue en cours du 10 juillet 2026

- Les quatre cibles natives sont régénérables depuis un clone préparé, sans clic préalable dans Godot.
- Le binaire iOS compile réellement pour arm64 avec le déploiement minimum 16.0 ; le projet généré emploie la méthode `app-store`.
- L’app macOS contient bien les deux architectures. Sa signature ad hoc est correcte pour la QA locale, pas pour une distribution commerciale.
- L’exécutable Windows n’embarque plus le PCK, ce qui permettra une signature Authenticode sans invalider les données du jeu.
- Aucun paquet n’est qualifié « boutique » tant que les certificats et les essais physiques ne sont pas verts.
- Boucle suivante exécutée au Sprint 11 : raccord StoreKit 2 et parcours démo → achat → restauration sous façade Web locale puis build iOS.

## Sprint 11 — StoreKit 2 et droits commerciaux

Objectif : supprimer les déverrouillages de préproduction et faire dépendre chaque droit payant d’un résultat Apple vérifié, tout en conservant une maquette Web testable sans débit.

- [x] `PRE_RELEASE_UNLOCK_ALL` et l’achat Web automatique retirés du runtime.
- [x] Plugin officiel Godot StoreKit 2 recompilé contre les headers exacts Godot 4.7.
- [x] Bibliothèques debug/release arm64 versionnées avec licence, provenance et SHA-256.
- [x] Plugin activé dans le preset iOS ; StoreKit.framework, Swift et symbole d’initialisation contrôlés après chaque build.
- [x] Adaptateur `ClassDB` commun sans dépendance iOS au chargement Web/desktop.
- [x] Prix localisé et état asynchrone affichables dans le paywall.
- [x] États acheté, restauré, en attente, différé, annulé, échoué, expiré et remboursé traités.
- [x] Remboursement/expiration révoquent le droit ; produit inconnu toujours refusé.
- [x] Cache offline atomique avec backup et récupération après corruption.
- [x] Sandbox Web limité à localhost, explicitement marqué « aucun débit » et réinitialisable.
- [x] Arguments sandbox refusés dans les exports Release desktop ; marqueur Web local isolé et testé.
- [x] Paywalls wide 1280×720 et portrait 390×844 validés sans erreur console.
- [x] Build Web 135 et compilation iOS arm64 avec StoreKit liés.
- [ ] Produits App Store Connect créés et transactions sandbox validées sur iPhone/iPad physiques.

### Revue en cours du 10 juillet 2026

- Le build boutique ne débloque plus rien par simple constante : la démo reste à cinq stages tant qu’Apple n’a pas confirmé le produit.
- Une requête d’achat conserve le paywall jusqu’au callback ; `PENDING`/Ask to Buy n’accorde jamais le contenu trop tôt.
- Le jeu complet et l’Atelier sont indépendants. La restauration d’un produit n’ouvre pas l’autre.
- Le domaine Web public montre « achats disponibles dans l’app iOS » ; seul localhost accepte `?store-sandbox=1`.
- Le plugin amont n’ayant pas d’archive Godot 4.7, sa reconstruction et l’unique include de compatibilité sont documentés et contrôlés par hash.
- Prochaine boucle : créer les produits Apple, signer un build device et effectuer la matrice achat/restore/refund physique.

## Sprint 12 — Défi quotidien et rétention saine

Objectif : offrir un rendez-vous court et comparable sans énergie, récompense forcée ni dépendance serveur, puis préparer la future remontée Game Center.

- [x] Identifiant UTC canonique et seed stable commune à toutes les plateformes.
- [x] Ruleset versionné et contexte numérique stable pour ne pas mélanger deux générations dans un futur classement.
- [x] Cinq niveaux uniques choisis dans cinq paliers croissants du pack IA 50.
- [x] Difficulté NORMAL verrouillée, aucun continue et replay libre pour une comparaison honnête.
- [x] Bandeau or responsive au titre, sélection tactile et raccourci clavier `5`.
- [x] Meilleur score, meilleur stage, tentatives, victoire et série de participation stockés localement.
- [x] Série fondée sur la participation, pas sur la victoire ; aucun achat, énergie ou pénalité d'absence.
- [x] Écriture atomique avec backup et idempotence par `run_id` après crash.
- [x] Checkpoint de défi accepté seulement pour la même date UTC ; ancien défi actif purgé sans contaminer le nouveau.
- [x] Médailles et meilleurs scores de campagne isolés du classement quotidien.
- [x] Build Web 136 et suite portée à 34 tests headless.
- [~] Classement Game Center raccordé et compilé ; validation de l’initialisation sur appareils Apple encore requise.

### Revue en cours du 10 juillet 2026

- Le défi gratuit expose chaque jour un échantillon progressif du pack complet sans ouvrir les campagnes payantes.
- Une même date produit le même ordre de niveaux sur Web, iOS, macOS, Windows et Linux.
- Le format local est déjà idempotent ; l’identifiant quotidien et le contexte `jour + ruleset` préparent une future soumission Game Center sans comparer deux versions incompatibles.
- Boucle locale suivante exécutée au Sprint 13 : contrat Game Center optionnel, file offline et build iOS ; validation réelle après signature Apple.

## Sprint 13 — Game Center quotidien et mode hors ligne

Objectif : publier uniquement les vrais nouveaux records quotidiens sans rendre le jeu dépendant du réseau ou du compte Apple.

- [x] Adaptateur `platform/game_center.gd` sans dépendance du cœur de gameplay.
- [x] Initialisation du joueur au démarrage iOS ; Web, macOS, Windows et Linux restent jouables sans singleton natif.
- [x] Seul un score positif améliorant le best du jour courant est mis en file.
- [x] File JSON atomique avec backup, limite bornée, coalescence du meilleur score et retry exponentiel.
- [x] Acquittement strict par `submission_id` ; événement tardif ou étranger ignoré.
- [x] Contexte entier `date UTC + ruleset` transmis avec le score pour auditer les règles actives.
- [x] Scores d’un ancien jour purgés au changement UTC afin de ne jamais contaminer l’occurrence courante.
- [x] Échec Game Center non bloquant : défi, profil, XP, éclats et reprise restent locaux et autoritaires.
- [x] Bouton `RANK` au titre en mode quotidien ; message explicite sur Web et dashboard natif sur iOS.
- [x] Plugin Game Center recompilé arm64 contre Godot 4.7, API de score Apple moderne, patch et SHA-256 conservés.
- [x] Preset iOS : plugin, `GameKit.framework`, exigence `gamekit` et entitlement `com.apple.developer.game-center` actifs.
- [x] Build Web 137 validé en 1280×720 et 390×844 sans erreur console.
- [x] Compilation iOS Release arm64 non signée avec GameKit, StoreKit 2, Swift et les deux symboles d’initialisation.
- [x] Suite portée à 35/35 tests headless.
- [ ] Créer dans App Store Connect le leaderboard quotidien récurrent `com.m4d135.ricochey.daily`.
- [ ] Activer Game Center sur l’App ID et valider connexion, score, mode avion, retry et changement de jour sur iPhone/iPad signé.

### Revue du 10 juillet 2026

- Le classement distant améliore la rétention sans énergie ni récompense payante et ne peut jamais bloquer une sauvegarde locale.
- La sécurité la plus importante est transactionnelle : un score ne disparaît qu’après l’accusé exact du plugin natif.
- La limite assumée est saine : un score resté hors ligne après minuit demeure dans l’historique local mais n’est plus envoyé à l’occurrence Game Center du nouveau jour.
- Prochaine boucle locale : préparation App Store (métadonnées, confidentialité, matrice TestFlight) et instrumentation locale opt-in ; les validations Game Center réelles dépendent d’App Store Connect et d’un appareil signé.

## Sprint 14 — Dossier App Store, confidentialité et TestFlight

Objectif : transformer l’état technique en dossier de soumission auditable sans prétendre que les opérations externes ont déjà été réalisées.

- [x] Métadonnées App Store FR/EN structurées et contrôlées : nom, sous-titre, texte promotionnel, description, mots-clés et achats intégrés.
- [x] Pages publiques bilingues Support et Confidentialité intégrées au build Web, avec liens de navigation et contact cible explicite.
- [x] Politique cohérente avec le build actuel : aucun SDK publicitaire, tracking ou analytics tiers ; sauvegardes et métriques de jeu restent locales.
- [x] Preset iOS explicite : tracking désactivé, aucune catégorie de donnée déclarée collectée et motifs d’API obligatoires renseignés.
- [x] Garde-fou de build : manifeste plist valide, catégories/motifs exacts et copie empaquetée identique à la source exportée.
- [x] Matrice captures iPhone/iPad, notes de revue, scénarios StoreKit/Game Center et tests TestFlight documentés.
- [x] Build Web 138 contrôlé en 1280×720 et 390×844 ; pages légales sans débordement horizontal ni erreur navigateur.
- [x] Compilation iOS Release arm64 non signée avec manifeste de confidentialité, GameKit, StoreKit 2 et Swift.
- [x] Suite portée à 36/36 tests headless avec contrat de préparation à la soumission.
- [ ] NOM LEGAL A CONFIRMER avant publication des pages et de la fiche vendeur.
- [ ] BOITE SUPPORT A ACTIVER pour `support@ricochey.estrasse.fr` avant publication.
- [ ] Créer l’app, les produits et le leaderboard dans App Store Connect, répondre à la conformité DSA et effectuer les tests sur appareils signés/TestFlight.

### Revue du 10 juillet 2026

- Le dépôt contient désormais un dossier de soumission reproductible ; il ne remplace ni la déclaration finale du vendeur ni l’audit de l’archive signée.
- La réponse App Privacy « Données non collectées » est une candidate fondée sur le build actuel : les données locales ne quittent pas l’app et les services Apple ne sont pas des serveurs exploités par Ricochey.
- Les URL et l’adresse support sont des cibles de publication. Aucune page externe, boîte mail ou configuration App Store Connect n’a été créée pendant ce sprint.
- Prochaine boucle locale : télémétrie strictement opt-in, locale et exportable, puis production automatisée des captures boutique ; les validations commerciales restent externes.

## Sprint 15 — Données locales volontaires et partage hors ligne

Objectif : obtenir des signaux d’équilibrage utiles sans identifiant ni collecte distante, et supprimer toute contradiction entre le jeu et sa politique de confidentialité.

- [x] Audit croisé sur un snapshot isolé via trois rôles Claude Code dans tmux sur david-pc : confidentialité, implémentation Godot et revue de code.
- [x] Suppression du partage réseau historique de l’éditeur, de `HTTPRequest` et des routes serveur associées.
- [x] Import, export et presse-papier JSON hors ligne conservés ; la vitrine précise qu’aucun envoi serveur n’a lieu.
- [x] Mesures de stage désactivées par défaut, sans création de fichier au démarrage et sans envoi automatique.
- [x] Schéma fermé : mode, stage, difficulté, résultat, durée, contacts, réussites, morts et boosts uniquement ; aucun identifiant, date, score, position, nom ou contenu créé.
- [x] Historique FIFO limité à 256 résumés, écriture atomique, backup dès la première sauvegarde, récupération après corruption et version inconnue refusée.
- [x] Résultats terminaux `cleared`, `gameover` et `quit` déduits sans confondre une perte de vie avec un abandon.
- [x] Panneau OPTIONS → DONNÉES : opt-in/out, compteur, copie JSON, effacement à double confirmation et retour.
- [x] Politique de confidentialité, support et notes App Review FR/EN alignés sur le comportement réel.
- [x] Build Web 139 validé en 1280×720, 390×844 et 844×390, sans chevauchement ni avertissement navigateur.
- [x] Compilation iOS Release arm64 non signée avec le même cœur de données locales.
- [x] Suite portée à 37/37 tests headless.

### Revue du 11 juillet 2026

- L’audit distant a trouvé un P0 réel : l’éditeur pouvait encore envoyer et récupérer des niveaux sur un serveur alors que la fiche de confidentialité promettait l’absence de serveur Ricochey. Le réseau a été retiré de ce sprint.
- La proposition de l’agent d’implémentation a été relue puis intégrée sélectivement : chemins de test isolés, versionnement fail-closed, backup initial, transitions terminales et contraintes responsive ont été renforcés avant validation.
- La candidate App Privacy reste « Données non collectées » tant qu’aucun résumé ne quitte l’appareil. Toute future synchronisation exigera une nouvelle revue de confidentialité et des déclarations adaptées avant activation.
- Aucun déploiement externe, compte, boîte support ou réglage App Store Connect n’a été modifié.
- Prochaine boucle locale : automatiser les captures App Store et organiser les playtests signés iPhone/iPad ; l’identité vendeur, le support et App Store Connect restent des dépendances externes.

## Sprint 16 — Épisodes fixes et commandes desktop sans ambiguïté

Objectif : remplacer les catégories techniques visibles par une offre compréhensible, préserver les sauvegardes existantes et rendre le changement de format évident sans alourdir l’écran.

- [x] Menu principal réduit à `ÉPISODE 1`, `ÉPISODE 2`, `ÉPISODE 3` et `INFINI` ; aucun libellé public IA ou Officiel.
- [x] Contrat éditorial commun : chaque épisode contient 50 stages fixes, générés comme base puis retravaillés et validés manuellement.
- [x] Épisode 1 relié au pack existant de 50 stages et renommé publiquement sans casser les médailles, checkpoints ou sauvegardes historiques.
- [x] Épisodes 2 et 3 visibles comme `BIENTÔT`, non lançables et sans achat proposé tant que leurs contenus manuels n’existent pas.
- [x] Aucun faux doublon de l’Épisode 1 utilisé pour remplir les futurs packs.
- [x] Infini conservé comme génération procédurale à l’exécution, hors carte de campagne fixe.
- [x] Anciennes clés `official`, `generated` et `personal` migrées vers l’Épisode 1 pour les données locales compatibles.
- [x] Contrat desktop exclusif : `Q` avance, `S` booste et `D` bascule horizontal/vertical ; `D` ne peut plus activer le boost.
- [x] Indicateur d’orientation réduit à 64×22 px au titre et 54×20 px en jeu, avec contraste atténué mais grande zone cliquable conservée.
- [x] Site, paywall, métadonnées App Store, notes de revue et documentation alignés sur les épisodes et l’achat unique.
- [x] Build Web 140 contrôlé en 1280×720, 390×844 et 844×390, sans chevauchement ni avertissement navigateur.
- [x] Compilation iOS Release arm64 non signée avec le même catalogue d’épisodes.
- [x] Suite portée à 38/38 tests headless, dont contrats du catalogue et des commandes desktop.

### Revue du 11 juillet 2026

- Le vocabulaire joueur décrit désormais le produit vendu, tandis que les anciens identifiants restent confinés à la compatibilité interne.
- Le petit pictogramme `D` ne rivalise plus avec le HUD ; son hitbox reste confortable à la souris et le clic bascule immédiatement le monde horizontal/vertical.
- Les futurs épisodes sont annoncés sans simuler de contenu ni déclencher de paywall prématuré.
- Aucun déploiement externe ni réglage App Store Connect n’a été effectué.
- Prochaine boucle locale : automatiser les captures App Store puis préparer les playtests signés iPhone/iPad.

## Sprint 17 — Passages confortables et atelier admin local

Objectif : supprimer les faux passages théoriquement possibles mais désagréables en jeu, puis donner à David un accès de développement rapide aux 50 stages et au brouillon éditorial sans exposer un contournement dans la version publique.

- [x] Audit individuel des 395 ouvertures du pack Épisode 1 ; un grand trou ne peut plus masquer un petit triangle dangereux sur le même mur.
- [x] Contrat commun `PassageSafety` : 64 unités de tolérance de visée et 90 unités de marge de raquette par rapport aux limites du tunnel.
- [x] Les 90 triangles conservent une taille minimale de 400×360 et leur centroïde de passage reste décollé du sol/plafond.
- [x] Les 70 sliders restent atteignables aux deux extrémités de leur course, avec une réserve supplémentaire au bord.
- [x] Le lint de l’éditeur contrôle chaque ouverture contre le format portrait iPhone, même si l’auteur travaille en wide.
- [x] Validation d’un niveau refusée tant qu’un mur est plein, trop serré ou trop proche d’un bord ; raison exacte affichée en rouge dans l’outliner.
- [x] Mode admin protégé par hash : `?admin=1` accepté uniquement sur localhost Web et `F8` accepté uniquement dans une build native Debug.
- [x] Mauvais code refusé ; aucun code en clair dans le runtime ou les ressources publiques Web.
- [x] Saut direct vers n’importe quel stage 1–50, vies infinies optionnelles et badge `ADMIN LOCAL` persistant.
- [x] Éditeur admin relié au brouillon Épisode 1, initialisé depuis le pack de production s’il n’existe pas, puis ouvert directement sur le stage choisi.
- [x] Session admin isolée des scores, médailles, checkpoints, télémétrie et game over boutique ; droits temporaires uniquement en mémoire et checkpoint antérieur restauré à la sortie.
- [x] Panneau responsive validé en 1280×720 et 390×844 ; contenu défilable en 844×390 pour garder Fermer/Quitter accessibles.
- [x] Sweep intégral des 50 stages avec vies finies : 50/50 franchis ; pilote novice de référence : 10/10 franchis.
- [x] Cassette attract régénérée sans perte sur deux largeurs et ramenée aux 20 stages réellement montrés, réduisant le PCK Web d’environ 15,7 à 11,3 Mo.
- [x] Build Web 141 contrôlé sans erreur navigateur et compilation iOS Release arm64 non signée validée avec StoreKit 2 et Game Center.
- [x] Suite portée à 40/40 tests headless.

### Revue du 11 juillet 2026

- Le défaut principal venait du contrat de validation : il cherchait seulement une ouverture possible par mur. La règle porte maintenant sur chaque forme visible et sur toute la course des ouvertures coulissantes.
- Les réglages sont appliqués comme tuning versionné après le JSON généré ; le pack source reste traçable et les retouches pourront continuer à la main dans le brouillon.
- Le code admin protège des ouvertures accidentelles, tandis que la vraie frontière reste le couple localhost explicite/build Debug. Les builds Web publics et natives Release n’instancient pas le panneau.
- L’éditeur de niveaux autosauvegarde volontairement le brouillon ; aucune progression joueur n’est écrite pendant une session admin.
- Aucun déploiement externe ni réglage App Store Connect n’a été effectué.
- Prochaine boucle : playtest humain ciblé des stages à triangles, validation tactile sur iPhone/iPad signé, puis captures App Store définitives.

## Sprint 18 — Frontière physique entre atelier et versions commerciales

Objectif : conserver un atelier Web rapide pour les retouches tout en garantissant qu’aucun panneau, garde d’accès ou hash admin n’entre dans un paquet destiné au public.

- [x] Dépendances admin retirées des `preload` de la scène principale ; chargement dynamique uniquement après validation du contexte d’exécution.
- [x] Preset `Web Admin` séparé, marqué par la feature `admin_tools` et exporté dans `build-web-admin/`, répertoire ignoré par Git.
- [x] Presets `macOS Admin` et `iOS Admin` séparés, Debug uniquement, bundle `com.m4d135.ricochey.admin` et sorties locales ignorées par Git.
- [x] Les presets Web public, iOS, macOS, Windows et Linux excluent physiquement `admin_panel.gd`, `admin_access.gd` et leurs ressources compilées.
- [x] Le Web Admin exige à la fois localhost, `?admin=1`, la feature dédiée et le code hashé ; le Web public refuse l’accès même avec localhost et le paramètre.
- [x] Vérificateur binaire `verify-admin-artifact.sh` branché sur les quatre builds natifs et avant tout déploiement Web public.
- [x] Vérification inverse sur la maquette développeur : le build échoue si le panneau ou son garde manque.
- [x] Vérification inverse étendue aux variantes macOS/iOS développeur via `build-native-admin.sh`, sans archive ni chemin de distribution.
- [x] Preuve binaire : PCK Web public, ELF Linux, PCK Windows, PCK macOS et PCK iOS sans route admin ; PCK Web/macOS/iOS Admin contenant bien les deux ressources attendues.
- [x] Validation navigateur en 1280×720 : Web public inerte avec `?admin=1` et F8, Web Admin verrouillé puis déverrouillé avec ses outils, aucune erreur ni aucun avertissement console.
- [x] Build Web public 142 et compilation iOS Release arm64 non signée validés avec StoreKit 2, Game Center et runtime Swift.
- [x] Suite maintenue à 40/40 tests headless avec contrats des presets et du pipeline renforcés.

### Revue du 11 juillet 2026

- La protection n’est plus seulement logique : les ressources sensibles sont absentes des artefacts commerciaux et leur réapparition bloque automatiquement le build ou le déploiement.
- L’atelier reste volontairement local et reproductible avec une commande dédiée ; son répertoire et son preset sont distincts du Web public.
- Le code admin n’est toujours pas présenté comme un secret de sécurité : il complète la séparation d’artefact, la feature d’export et la contrainte localhost.
- Aucun déploiement externe ni réglage App Store Connect n’a été effectué.
- Prochaine boucle : playtest humain des passages retouchés sur iPhone/iPad signé, puis captures boutique et validation TestFlight.

## Sprint 19 — Répétitions boutique et audit tactile en jeu

Objectif : préparer une série App Store reproductible sans confondre maquette locale et preuve iOS finale, puis utiliser ces cadrages pour trouver les défauts tactiles encore invisibles dans les écrans de titre.

- [x] Plan unique de dix compositions : cinq iPhone 6,9″ et cinq iPad 13″, en portrait/paysage selon le contenu présenté.
- [x] Rendu local Mobile/Metal aux dimensions logiques iOS, puis production contrôlée aux pixels Apple exacts `1320×2868`, `2868×1320`, `2064×2752` et `2752×2064`.
- [x] Chaque répétition est opaque, marquée `APERÇU LOCAL`, rangée sous `PREVIEW_ONLY` et explicitement interdite d’envoi à App Store Connect.
- [x] Plan et sorties PREVIEW exclus des cinq paquets commerciaux ; le vérificateur binaire bloque leur réapparition comme il bloque déjà les ressources admin.
- [x] Mode de cadrage limité aux builds Debug : profil/checkpoint vierges en mémoire, StoreKit et Game Center non initialisés, éditeur temporaire nettoyé à la sortie.
- [x] Sept états reproductibles : titre, tunnel, boost, défi quotidien, carte 13 chapitres, atelier et accessibilité.
- [x] La date quotidienne fixe reste réservée aux PREVIEW ; une capture signée affiche la date UTC réelle du lancement.
- [x] Audit visuel complet des dix cadrages sur Metal ; carte complète, atelier, options d’accessibilité et compositions iPhone/iPad contrôlés.
- [x] Défaut mobile corrigé : score et FPS sont désormais placés au-dessus de la rangée tactile, sans recouvrir `ATELIER +`, `PAUSE`, `BOOST` ou `QUIT`.
- [x] Défaut d’interaction corrigé : l’ancienne hitbox large d’Atelier ne déborde plus sur Pause ; reprise tactile rejouée dans le Web public.
- [x] Build Web public 143 validé en 390×844 et 1280×720 sans erreur ni avertissement console.
- [x] Linux x86_64, Windows x86_64, macOS universel et iOS arm64 reconstruits sans ressources admin ; compilation iOS Release non signée avec StoreKit 2, Game Center et Swift validée.
- [x] Suite portée à 41/41 tests headless, avec contrat des formats, de l’isolation, des hitboxes et du pipeline PREVIEW.

### Revue du 11 juillet 2026

- La répétition n’a pas été traitée comme une formalité marketing : elle a exposé deux P0 tactiles réels dans le HUD de jeu, ensuite reproduits et corrigés sur le Web public.
- Les sorties locales ne peuvent pas être prises pour des captures finales : bandeau visible, dossier dédié, avertissement écrit et documentation de passage à l’app signée.
- Les scènes de cadrage n’accordent aucun droit persistant et n’appellent aucun service commercial Apple ; achats et classement restent à tester séparément en sandbox réel.
- Aucun déploiement externe, upload App Store Connect ou validation sur appareil physique n’a été prétendu.
- Prochaine boucle : installer la révision signée sur iPhone/iPad, exécuter la matrice tactile/thermique, remplacer les dix PREVIEW par les captures système puis ouvrir TestFlight interne.

## Sprint 20 — Préflight iOS physique et recette à preuves

Objectif : tenter honnêtement la première installation matérielle, séparer les blocages du projet de ceux du compte et de la toolchain Apple, puis rendre la reprise exécutable sans pouvoir déclarer un faux PASS.

- [x] iPhone 15 Pro Max physique détecté et appairé ; modèle, OS, mode développeur, DDI et état de tunnel relevés par CoreDevice.
- [x] Identité Apple Development auditée par le sujet du certificat : Team ID réelle `GNXSSCX5F5`, configuration Xcode du bundle `com.m4d135.ricochey` corrigée.
- [x] Faux Team ID isolé : le nom lisible du certificat induisait en erreur ; son sujet `OU=GNXSSCX5F5` et les préférences Xcode donnent la vraie équipe.
- [x] État CoreDevice périmé corrigé : `device info details` confirme DDI disponible, tunnel connecté et iPhone iOS 27 présent dans les destinations Xcode 26.6.
- [x] Pipeline `ios-device-qa.sh` ajouté : préflight JSON, build signé, installation, lancement et cadrage Debug, avec sorties locales ignorées par Git.
- [x] Création/téléchargement de profil uniquement avec `--allow-provisioning-updates` ; enregistrement annuel d’appareil uniquement avec le second consentement `--allow-device-registration`.
- [x] Matrice versionnée de 45 cas : 17 iPhone, 10 iPad, 8 StoreKit/Game Center sandbox et 10 captures système finales.
- [x] Sessions QA locales avec environnement figé, statuts `TODO/PASS/FAIL/BLOCKED`, chemin de preuve obligatoire et validateur par scope ou global.
- [x] Matrice et sorties QA exclues de tous les presets (huit aujourd’hui) ; vérificateur binaire renforcé contre leur présence dans un paquet public.
- [x] Procédure officielle Apple documentée pour sélectionner un Xcode compatible, reconnecter le compte d’équipe et décider explicitement d’un slot appareil.
- [x] Variante iOS Admin compatible Personal Team : StoreKit/Game Center restent dans le public mais sont retirés de l’outil local ; profil créé, iPhone inscrit, signature validée et app installée.
- [x] Développeur approuvé sur l’iPhone, lancement CoreDevice réussi et processus `RicocheyAdmin` confirmé actif.
- [ ] Recette tactile/thermique et preuves de la matrice iPhone restent à exécuter.
- [x] Suite portée à 42/42 tests headless avec contrat de sécurité et de preuve du pipeline matériel.

### Revue du 11 juillet 2026

- Le téléphone existe bien, mais « appairé » ne signifie ni prêt au debug ni signable. Les quatre axes code, signature, connexion et recette sont désormais rapportés séparément.
- L’iPhone n’a été inscrit qu’après autorisation explicite des deux options de provisioning ; le script conserve cette double barrière pour les prochains appareils.
- La signature et l’installation Admin sont prouvées, mais aucune session tactile, mesure thermique ou capture système n’est revendiquée tant que la matrice n’a pas de preuves locales.
- Le code iOS Release public arm64 reste validé sans signature avec StoreKit/Game Center ; la variante Personal Team est strictement locale et sans capacités commerciales.
- Aucun upload App Store Connect, TestFlight ou réglage commercial n’a été effectué.
- Prochaine boucle : exécuter le scope iPhone, relever fluidité/chauffe/rotations et joindre les preuves à la session QA.

## Sprint 21 — Preuve desktop native et HUD de build sûr

Objectif : sortir de la seule validation structurelle des exports desktop, exécuter le vrai paquet Release sur une seconde machine et transformer les constats en recette rejouable sans survendre Windows.

- [x] Paquets Linux et Windows Build 144 reconstruits depuis la même base, archives contrôlées par checksum et transférées dans un espace QA isolé de david-pc.
- [x] Vrai binaire Linux x86_64 lancé sous Ubuntu avec Godot 4.7, Vulkan 1.4.329 et NVIDIA GeForce RTX 5090 ; aucun `ERROR:` moteur ou script.
- [x] Séquence desktop complète acquittée : D bascule le monde, `1`/Espace lance, Q avance, S booste, P met en pause et C reprend le même `run_id`.
- [x] Réglage de format, lancement, boost, checkpoint actif et reprise validés depuis les fichiers locaux d’un HOME/XDG neuf, sans contaminer le profil du poste.
- [x] Matrice native Build 144 verte en 800×600, 720×1280, 1280×720 et 2560×1080, avec dimensions PNG exactes et inspection visuelle.
- [x] Défaut HUD corrigé : l’ancien texte interne `web sprint 143-store-capture` a disparu ; `BUILD 144` est discret, placé dans un espace calculé et masqué si nécessaire.
- [x] Web Build 144 contrôlé en 1280×720, 390×844 et 844×390 ; D, canvas exact, responsive et console sans erreur ni avertissement.
- [x] Script `qa/linux_native_smoke.sh` ajouté : Xvfb, focus vérifié, touches maintenues, acquittements persistants, logs Godot, captures et reprise.
- [x] Matrice commune de 21 cas Linux/Windows/macOS ajoutée sans faux PASS ; les preuves d’une machine restent locales à sa session.
- [x] Ressources QA desktop exclues de tous les presets (huit aujourd’hui) et détectées par le vérificateur binaire si elles réapparaissent dans un artefact public.
- [x] Probe Wine 9.0 documenté en échec `EXCEPTION_ACCESS_VIOLATION` avant le log Godot ; ce résultat ne valide ni n’invalide Windows natif.
- [ ] Windows 10/11 natif et macOS interactif : à rejouer sur leurs OS avec la matrice et des preuves locales.
- [x] Suite portée à 43/43 tests headless ; exports Linux/Windows et PCK Web publics validés sans admin, PREVIEW ou ressources QA.

### Revue du 11 juillet 2026

- Le premier bénéfice produit est visuel : le numéro de build reste disponible au support sans passer derrière les commandes ni exposer un nom de sprint interne.
- Le premier bénéfice d’ingénierie est l’acquittement : la recette ne suppose plus qu’une frappe envoyée est une frappe reçue, notamment pendant la création du cache Vulkan.
- Xvfb prouve le binaire, le renderer, le clavier et la persistance dans un environnement isolé ; il ne remplace pas un playtest humain avec gestionnaire de fenêtres et GPU d’entrée de gamme.
- Le paquet Windows est intègre et correctement construit, mais Wine n’est pas Windows. Le verdict Windows reste explicitement `NON VALIDÉ` jusqu’au passage des cas `WIN-*` sur Windows réel.
- Les règles KBZA ont guidé l’isolation : aucune installation de service, aucun LLM local et aucun arrêt des services mémoire de david-pc.
- Aucun déploiement Web, signature, upload boutique ou réglage App Store Connect n’a été effectué.
- Prochaine boucle : recette macOS interactive locale, puis Windows natif sur david-pc lorsqu’un environnement Windows réel est disponible ; en parallèle, reprendre l’iPhone signé dès que Xcode 27 et le compte d’équipe sont opérationnels.

## Sprint 22 — Fenêtrage et preuves Metal macOS

Objectif : exécuter le vrai bundle Release sur macOS, corriger les écarts découverts dans le chemin natif et produire des preuves de rendu rejouables sans confondre clics équivalents et validation du clavier.

- [x] Défaut natif reproduit : `--windowed` était présent dans les arguments moteur mais absent des seuls arguments utilisateur consultés, donc macOS forçait malgré tout le plein écran.
- [x] Runtime corrigé pour reconnaître `--windowed` dans les deux canaux, tout en conservant le plein écran normal lorsqu’aucune demande fenêtrée n’existe ; contrat unitaire ajouté.
- [x] Bundle Build 144 reconstruit, universel arm64/x86_64, bundle id `com.m4d135.ricochey`, signature ad hoc et SHA-256 `def51877faaf8d9f99e0f3249bf8140b73d65ebaa9738bb6e31ef8f9cdd09c05`.
- [x] Vrai bundle observé en fenêtre 1280×720 avec Godot 4.7, Metal 4.0 et Apple M5 ; aucune erreur moteur ou script, seulement les deux conversions RGB8→RGBA8 déjà connues.
- [x] Matrice de captures Metal verte en 800×600, 720×1280, 1280×720 et 2560×1080 ; dimensions exactes et inspection visuelle sans chevauchement, coupe ou mauvais centrage.
- [x] Web public Build 144 réexporté après le correctif et contrôlé en 1280×720, 390×844 et 844×390 : canvas exact, responsive propre et aucun avertissement ou erreur navigateur.
- [x] Scénario souris dans un HOME neuf : bouton D enregistré en portrait, Épisode 1 lancé, clic droit compté comme boost, checkpoint actif et `QUIT` revenu au titre.
- [x] Persistance inter-processus : bundle fermé puis relancé avec le même profil QA ; `REPRENDRE S1` a restauré le même `run_id`, le stage 1 et les 4 vies.
- [x] Script `qa/macos_native_capture.sh` ajouté avec profils isolés, watchdog, contrôle universel, preuve Metal, dimensions 1×/2× et rejet des erreurs ; ressource exclue et détectée dans les artefacts publics.
- [ ] Clavier macOS Q/S/D/P/C, pause, plein écran et backing Retina : à rejouer humainement, l’injection clavier de l’outil local n’atteignant pas le canvas Godot.
- [ ] Windows 10/11 natif : toujours non validé ; l’échec Wine reste hors verdict Windows.
- [x] Suite conservée à 43/43 tests headless et vérification des ressources QA étendue au nouveau script macOS.

### Revue du 11 juillet 2026

- La recette a trouvé un vrai défaut de plateforme avant la documentation : un argument Godot valide était annulé par une décision plein écran prise trop tôt dans le jeu.
- Les clics prouvent le routage souris, le changement de format, le boost et la reprise ; ils ne sont pas renommés artificiellement en preuves Q/S/D/P/C.
- Les captures Godot sortent ici à l’échelle logique 1×. Le projet autorise HiDPI, mais la netteté Retina reste un contrôle visuel physique distinct.
- Les profils de test vivent sous `/tmp`, sans contaminer la sauvegarde personnelle et sans embarquer leurs chemins dans le produit.
- L’app est signée ad hoc pour QA locale : notarisation Developer ID, durcissement runtime et distribution commerciale restent à faire.
- Aucun déploiement, upload boutique, certificat, service KBZA ou réglage App Store Connect n’a été modifié.
- Prochaine boucle : contrôle humain clavier/Retina sur Mac, puis Windows natif et iPhone signé dès disponibilité des environnements réels.

## Sprint 23 — Styles gagnés en jouant et méta-progression visible

Objectif : transformer les dix skins déjà présents dans la logique de progression en une récompense réellement accessible, lisible sur mobile et strictement cosmétique, sans ajouter de monnaie payante ni encombrer le menu principal.

- [x] Audit du système existant : achats en éclats et persistance étaient testés dans le cœur, mais aucun écran, rendu ou son du runtime ne consultait l’équipement.
- [x] Entrée `STYLE` ajoutée dans Options, sans cinquième bouton au menu principal ; rangée d’actions rééquilibrée en `RESTORE / STYLE / DONNEES / SORTIR`.
- [x] Panneau tactile avec cinq billes et cinq raquettes, aperçu coloré, prix, états `ACQUIS`/`EQUIPE`, solde d’éclats et retour explicite.
- [x] Économie locale seulement : les éclats sont gagnés en jouant, aucun pack de monnaie, hasard, publicité, vie, boost ou avantage de gameplay n’est vendu.
- [x] Achat et rééquipement reliés au profil atomique ; refus sans débit si le solde est insuffisant, rollback si la sauvegarde échoue et migration des anciens profils inchangée.
- [x] Bille raccordée comme traitement léger du chrome et de la traînée, sans effacer les vrais reflets ; raquette teintée hors power-up et timbre de rebond calé sur sa matière équipée.
- [x] Lisibilité gameplay protégée : couleurs animées des power-ups gardent la priorité sur le style de raquette ; collision, vitesse, score et difficulté restent inchangés.
- [x] Défaut de calque trouvé en 844×390 puis corrigé : les commandes du titre et le bouton Lancer ne sont plus dessinés derrière Options/STYLE.
- [x] Web public Build 145 contrôlé en 1280×720, 390×844 et 844×390, avec canvas exact, cartes tactiles distinctes, message d’éclats insuffisants et aucun avertissement/erreur navigateur.
- [x] Export macOS Build 145 universel arm64/x86_64 et matrice Metal 800×600, 720×1280, 1280×720, 2560×1080 verts ; archive SHA-256 `37e076f30fd8b9c9673c16e3bd45dff2a7cd92a6f2700f080c17d61a07396f6f`.
- [x] Suite portée à 44/44 tests headless avec contrat dédié : catalogues, apparences, timbre, géométrie tactile, achat, refus et persistance isolée.
- [~] Baseline automatisée de cinq runs ajoutée au Sprint 24 ; les prix restent à confirmer par cinq runs humains réels.

### Revue du 11 juillet 2026

- La valeur du sprint n’est pas d’ajouter dix objets : elle est de rendre visible une boucle de récompense qui existait déjà mais ne produisait aucun désir ni choix joueur.
- `STYLE` reste derrière Options pour préserver la promesse de menu simple `ÉPISODE 1 / 2 / 3 / INFINI` demandée par David.
- Le traitement chromé évite le piège du skin plat : Ricochey garde sa bille miroir et son identité néon, tout en rendant l’équipement perceptible par la traînée et le son.
- La monnaie reste un compteur local sans valeur monétaire, serveur ou achat intégré. Les deux seuls produits StoreKit demeurent des déverrouillages permanents.
- Le prochain risque est économique, pas technique : des prix trop hauts rendraient le panneau décoratif, des prix trop bas annuleraient la progression. Le playtest doit décider.
- Aucun déploiement Web, achat App Store Connect, signature ou service externe n’a été modifié.
- Prochaine boucle locale : mesurer cinq runs de démo et ajouter un aperçu de prochaine récompense seulement si les données de pacing le justifient.

## Sprint 24 — Économie anti-farm et prochain objectif

Objectif : mesurer la vitesse réelle de la méta-progression créée au Sprint 23, supprimer l’exploitation du score répété et donner une cible lisible sans modifier les prix sur une intuition.

- [x] Banc `qa_cosmetic_economy.gd` ajouté : cinq runs déterministes de la démo exacte, avec latence, imprécision et vitesse de raquette progressives ; sortie machine `ECONOMY_JSON` et mention explicite `MODELISES`, jamais `HUMAINS`.
- [x] Défaut mesuré avant correction : 110 442–112 235 points en 110,7–129,1 s donnaient 383–389 éclats par run ; le premier style coûtait moins d’un run, le profil atteignait le niveau 9 après un run et le niveau 19 après cinq.
- [x] Cause corrigée dans le cœur : le score explosif de l’arcade alimentait directement monnaie et XP sans plafond, donc les reprises et rebonds répétés devenaient une stratégie de farming.
- [x] Nouveau budget par stage récompensé : base de 6 éclats + 40 XP, bonus score limité à 4 éclats + 80 XP ; un stage produit au maximum 10 éclats et 120 XP, y compris avec un score hostile.
- [x] Entrées de run durcies avant conversion entière et cumuls saturés à leurs bornes ; un score géant, un compteur négatif ou une boutique de type inconnu ne mutent plus le profil hors contrat.
- [x] Prix conservés : les mêmes cinq runs donnent maintenant 50 éclats/600 XP chacun, soit 250 éclats et niveau 5 ; Cyan devient accessible au run 3 et Or au run 4 sans dépense préalable.
- [x] `OPTIONS → STYLE` annonce le prochain style, la progression `courant/prix`, l’état disponible et la collection complète, tout en rappelant que les éclats sont gagnés en jouant.
- [x] Contrat `test_economy_pacing.gd` ajouté : fenêtre cinq runs, route après achat, plancher sans score et caps anti-farm ; suite portée à 45/45 tests headless.
- [x] Web public Build 146 contrôlé en 1280×720, 390×844 et 844×390 : canvas/buffer/viewport exacts, objectif lisible, aucune coupe et aucun avertissement/erreur navigateur.
- [x] PCK public vérifié sans admin, PREVIEW ni ressources QA ; SHA-256 `56f9751bedf56654b854d42abd732dc8d05666a3d4cac6f366a93415b57f175c`.
- [ ] Faire cinq runs humains chronométrés : noter score, stage, durée, morts, éclats ressentis et moment du premier achat avant toute nouvelle variation des constantes.

### Revue du 11 juillet 2026

- Le défaut n’était pas « les prix sont trop bas » : c’était une conversion score→monnaie incompatible avec un score arcade volontairement exponentiel. Multiplier tous les prix aurait seulement masqué l’exploitation et rendu les petits runs stériles.
- La part fixe récompense l’avancée ; la part score conserve un intérêt au skill mais reste bornée par les stages réellement crédités, y compris après un continue.
- Le joueur faible qui termine cinq fois la démo avec zéro point bonus atteint encore Cyan au cinquième run ; le profil modélisé plus performant l’atteint au troisième. Cette fourchette doit maintenant être confrontée à un humain.
- Le prochain objectif est une information, pas une pression commerciale : aucune urgence, achat réel, pack d’éclats, hasard ou avantage gameplay n’a été ajouté.
- Aucune build native 146, publication Web, signature, transaction, configuration App Store Connect ou action sur les services KBZA/david-pc n’est revendiquée.
- Prochaine boucle : playtest humain local de cinq runs, puis ajustement éventuel d’une seule variable à la fois ; les QA Windows et iPhone restent dépendantes de leurs environnements réels.

## Sprint 25 — Fin de démo et conversion respectueuse

Objectif : préserver le pic de victoire et la valeur de la récompense avant de proposer le jeu complet, tout en gardant un achat permanent lisible, restaurable et sans déclenchement surprise.

- [x] Défaut produit isolé : à la victoire du cinquième stage, la récompense était créditée et sauvegardée, mais le paywall s’ouvrait dans la même transition et masquait immédiatement `ULTIMATE LIGHT`, le score et les éclats/XP gagnés.
- [x] Machine d’état `RicocheyDemoCompletionFlow` ajoutée : `CELEBRATION` puis `OFFER`, limitée aux vrais runs joueur terminant le pack gratuit ; attract, tutoriel, admin et test éditeur restent exclus.
- [x] La victoire reste désormais affichée sans minuterie ni achat. Un tap/clic ou Entrée/Espace ouvre l’offre ; Échap permet de revenir directement au titre sur ordinateur.
- [x] L’ouverture de l’offre ne débloque rien : le bouton d’achat/prix localisé constitue un second geste explicite. La restauration StoreKit reste disponible et Fermer termine proprement le parcours au menu.
- [x] Succès d’achat ou de restauration recharge le pack selon le droit obtenu puis revient au titre, sans laisser un écran de victoire réarmable ni un état commercial résiduel.
- [x] Panneau Jeu complet recomposé depuis une carte commune de 480 px maximum : achat, restauration et fermeture restent dans la carte et séparés en desktop, portrait et paysage bas.
- [x] Contrat `test_demo_completion.gd` ajouté : exclusions, transitions, absence d’achat au premier geste, achat sandbox au second, retour titre et géométrie tactile ; suite portée à 46/46 tests headless.
- [x] Web public Build 147 contrôlé en 1280×720, 390×844 et 844×390 : canvas/buffer/viewport exacts, aucun scroll, aucune coupe, fermeture fonctionnelle et aucune erreur/alerte console.
- [x] PCK public vérifié sans admin, PREVIEW ni ressources QA ; SHA-256 `8d25c5eadf93736448a6836598543eda77550cca9d4aac2f6d3d7cd3acc7d9f1`.
- [ ] Rejouer la fin des cinq stages avec un humain puis sur iPhone signé : vérifier temps de lecture de la récompense, compréhension du premier geste, prix localisé, annulation, achat et restauration sandbox réels.

### Revue du 11 juillet 2026

- Le problème n’était pas l’absence d’un paywall, mais son timing : vendre avant de laisser ressentir la réussite dévalorisait à la fois la récompense et l’offre.
- Le premier geste signifie maintenant « voir la suite », jamais « acheter ». La transaction reste entièrement confiée à StoreKit et à son bouton explicite.
- La sortie neutre est volontaire : Fermer revient au titre au lieu de remettre le joueur sur une victoire déjà terminée ou de rouvrir l’offre au tap suivant.
- Le Web public sans StoreKit peut présenter la valeur de l’offre et la disponibilité iOS sans accorder de droit ; le sandbox d’achat reste limité à localhost.
- Aucune build native 147, publication Web, transaction réelle, configuration App Store Connect, signature ou action sur KBZA/david-pc n’est revendiquée.
- Prochaine boucle : playtest humain complet de la démo ; en parallèle, le clavier/Retina macOS, Windows natif et l’iPhone signé restent les validations externes prioritaires.

## Sprint 26 — Contrôle tactile volontaire et Build 148

Objectif : supprimer toute avance subie en tactile, remettre le contrôle précis en défaut et répercuter le même contrat sur Web, macOS et iOS.

- [x] Mode **NORMAL** sélectionné au premier lancement : un doigt vise, deux avancent et trois boostent.
- [x] Mode **1 DOIGT** corrigé : le contact maintenu dirige et avance ; relâcher remet immédiatement l’avance et le throttle à zéro, hors impulsion BOOST déclenchée explicitement.
- [x] Migration versionnée : l’ancien défaut SIMPLE automatique bascule une fois vers NORMAL, tandis qu’un nouveau choix 1 DOIGT reste persisté.
- [x] Libellé Options, tutoriel, aide Web, métadonnées boutique, matrice iPhone/iPad et documentation alignés ; aucune promesse d’avance automatique ne subsiste.
- [x] Pipeline iOS signé durci pour Bash 3.2 macOS : aucune expansion de tableau vide sous `set -u`, sans autorisation implicite de provisioning.
- [x] Suite finale 46/46 verte, dont contrôles mobiles, exports, passages, Admin, StoreKit/Game Center et readiness App Store.
- [x] Web public Build 148 régénéré et contrôlé sans Admin ni ressources QA ; SHA-256 PCK `c37945527bb0a903b1e035da549940f09b726111a4636df97fd4c1cbe3025728`.
- [x] macOS public universel et iOS public arm64 reconstruits ; le binaire iOS public conserve StoreKit 2, Game Center et le runtime Swift.
- [x] App Admin **Build 148** signée Apple Development, installée puis lancée avec succès sur l’iPhone 15 Pro Max après reconnexion CoreDevice.

### Revue du 13 juillet 2026

- « Un doigt » décrit maintenant un geste actif, pas un pilote automatique : le joueur peut s’arrêter pour lire un passage et reprendre par maintien.
- NORMAL est le choix commercial sûr, car la visée reste indépendante de la progression ; 1 DOIGT demeure une option de confort explicite.
- La première réinstallation physique a prouvé signature et transport de l’app corrigée. Le lancement a été refusé appareil verrouillé, puis le tunnel DDI a disparu après déconnexion ; aucune validation humaine du ressenti tactile n’est donc inventée.
- La Build 148 Web est locale et validée comme artefact, pas publiée sur le VPS dans cette boucle.

### Clôture appareil du 14 juillet 2026

- L’iPhone a retrouvé son tunnel DDI, l’app existante a été remplacée et `com.m4d135.ricochey.admin` a démarré réellement sur l’appareil.
- Signature, installation et lancement sont validés ; le ressenti des gestes NORMAL/1 DOIGT reste volontairement un contrôle humain à effectuer sur l’écran.

## Backlog priorisé

### P0 — Vente mobile

- [x] Tutoriel jouable en trois séquences courtes avec métriques de réussite locales.
- [~] Audit automatisé des dix premiers niveaux terminé ; playtest humain et checkpoints de runs longs à faire.
- [x] Contraste danger/bonus, option daltonisme et taille HUD.
- [x] Reprise instantanée, sauvegarde de progression et crash recovery.
- [~] Baseline et budget 60 fps automatisés ; validation iPhone d'entrée de gamme/WebKit encore requise.
- [x] Audio mixé, haptique réglable et mode silencieux iOS respecté par configuration.
- [~] Exports natifs reproductibles et architectures validées ; signatures boutique, notarisation et TestFlight encore requis.
- [~] StoreKit 2 relié et parcours asynchrone testé ; produits App Store Connect et transaction physique encore requis.
- [~] Game Center relié, file offline et entitlement validés ; leaderboard App Store Connect et test physique encore requis.

### P1 — Rétention saine

- [x] Médailles temps/précision/rebonds et meilleur score local.
- [~] Défi quotidien, best, série et classement Game Center raccordés ; occurrence App Store Connect et appareil signé à valider.
- [x] Carte de campagne en chapitres avec paliers visuels et dix styles bille/raquette achetés en éclats locaux.
- [x] Économie locale plafonnée par stage, prochain style visible et contrat cinq runs reproductible ; ressenti humain restant à confirmer.
- [x] Mesures locales opt-in pour abandon, décès et durée de niveau, bornées, exportables et effaçables.

### P2 — Atelier et communauté

- [x] Import/export JSON et presse-papier hors ligne.
- [ ] Codes de partage courts et validation serveur, différés jusqu’à disposer d’un backend, d’une politique de confidentialité et d’une modération adaptés.
- Filtres, favoris, difficulté déclarée et signalement.
- Modération avant catalogue public.

### P3 — Commercialisation

- [~] Démo gratuite, victoire/récompense avant offre, achat unique en second geste et restauration implémentés ; validation Apple sandbox sur appareil restante.
- Aucun achat de vies, aucune énergie et aucune publicité pendant un run.
- [~] Pages boutique et localisation FR/EN préparées ; identité légale, publication des URL, captures finales et bande-annonce restent à produire.

## Trajectoire plateformes

1. **Web** : boucle de prototypage, QA responsive, playtests rapides.
2. **macOS** : validation native clavier/souris/trackpad et packaging.
3. **iOS/iPadOS** : tactile, safe areas, haptique, StoreKit, Game Center, iCloud.
4. **Windows/Linux** : manette/clavier, résolutions, packaging et performance GPU variée.

Les quatre cibles finales restent des exports du même projet Godot. Toute divergence doit vivre derrière un adaptateur `platform/`, jamais dans le cœur de jeu.
