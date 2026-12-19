# Ricochey

## Version Mac native (FERRO)

[Versions Mac à télécharger](https://github.com/M4D135/ricochey-pack/releases)
· [Contrôles, compilation et état de la parité Unreal](source/ferro/MAC.md).

La préversion Apple Silicon est distincte de l'ancienne variante Godot
décrite ci-dessous. Elle demande macOS 15 ou ultérieur.

## Archives de la version Godot

**Statut au 8 septembre 2026 : projet Ricochey conservé.** L'ancien site
Web public a été retiré ; les sources Godot, niveaux et outils d'export restent
dans ce dépôt pour poursuivre le jeu.

Aucun gameplay, niveau, achat intégré ni build n'a été modifié par ce rangement.
Les résultats de tests, exports et essais appareils ci-dessous sont ceux déjà
documentés dans les sources ; ils ne constituent pas une nouvelle recette ni
une nouvelle publication.

Sources : [david/ricochey-pack sur Forgejo](https://git.estrasse.fr/david/ricochey-pack).

Ricochey est un jeu d’arcade 3D Godot 4.7, développé web-first puis exporté depuis la même base vers iOS/iPadOS, macOS, Windows et Linux. Le cœur de jeu est déterministe et séparé du rendu et des adaptateurs de plateforme.

**Ancien site public retiré :** `ricochey.estrasse.fr`. Les sources et exports locaux restent conservés.

## Gameplay

Le joueur renvoie une bille d’acier avec une raquette translucide dans un couloir néon continu. Il doit franchir des ouvertures fixes ou mobiles, casser les murs fragiles, éviter les guillotines et obstacles électriques, puis exploiter aimants, rebonds, multiball et power-ups sans laisser la bille s’échapper. Le déplacement de la raquette au contact imprime de l’effet à la trajectoire.

Le contenu public ne présente que quatre choix : **Épisode 1**, **Épisode 2**, **Épisode 3** et **Infini**. Chaque épisode est un pack de 50 stages générés puis retravaillés à la main ; Infini reste procédural. L’éditeur et les outils de test appartiennent exclusivement à la build Admin locale.

## État des sources conservées

- Build Web 148 documenté en horizontal et vertical, avec contrôles souris, clavier et tactiles ; son ancien hébergement public a été retiré.
- Rendu 3D Mobile/Metal déjà implémenté dans `source/godot/main3d.gd`.
- Menu public simplifié : Épisodes 1–3 en packs fixes de 50 stages retravaillés à la main, plus Infini procédural. L’Épisode 1 est jouable ; les deux suivants restent marqués `BIENTOT` jusqu’à leur validation.
- Tutoriel, défi quotidien déterministe, classement Game Center optionnel, accessibilité, sauvegarde atomique, reprise de run, carte 50 stages, médailles, audio/haptique et profil FLUIDE intégrés.
- Dix styles de bille/raquette accessibles via `OPTIONS → STYLE`, achetés uniquement avec les éclats locaux gagnés en jouant ; le prochain objectif est visible et les gains score/XP sont plafonnés par stage contre le farming.
- La fin des cinq stages gratuits montre d’abord la victoire et les récompenses ; un premier geste ouvre ensuite l’offre Jeu complet, et Fermer revient au menu sans achat automatique.
- Mesures de stage locales strictement opt-in, bornées, exportables/effaçables ; partage de niveaux limité au presse-papier hors-ligne pour préserver le contrat de confidentialité.
- Contrat de confort appliqué aux 395 ouvertures de l’Épisode 1 : triangles agrandis, passages décollés du sol/plafond et sliders atteignables sur toute leur course.
- Exports Admin locaux séparés pour Web, macOS et iOS afin de sauter vers un stage, tester en vies infinies et retoucher le brouillon de l’Épisode 1 sans contaminer la progression ; les cinq paquets publics excluent physiquement ces ressources.
- Dix répétitions boutique iPhone/iPad reproductibles, marquées PREVIEW et distinctes des captures physiques finales ; leur audit a aussi séparé score, FPS et commandes tactiles en jeu.
- Préflight iOS physique sans mutation, pipeline signé opt-in et matrice de 45 cas exigeant une preuve pour chaque verdict iPhone, iPad, sandbox et capture finale.
- QA macOS native sur Metal : lancement fenêtré corrigé, matrice 800×600 à 2560×1080 et reprise inter-processus validées ; contrôle clavier/Retina humain encore requis.
- 46 tests headless couvrant gameplay, goldens, mobile, persistance, épisodes, passages, économie/cosmétiques, fin de démo, admin local, accessibilité, captures boutique, QA appareil, QA desktop native, pacing, commerce, défi quotidien, Game Center, données locales, performance, exports et préparation App Store.
- Exports Release vérifiés : Linux x86_64, Windows x86_64, macOS universel arm64/x86_64 et iOS arm64.
- Projet Xcode configuré pour `com.m4d135.ricochey`, iOS 16, iPhone+iPad, A12 minimum et distribution App Store.
- Variante iOS Admin signée par la Personal Team `GNXSSCX5F5`, profil appareil créé, app installée et processus lancé sur l’iPhone 15 Pro Max ; recette tactile et thermique encore à effectuer.
- StoreKit 2 et Game Center compilés pour Godot 4.7, reliés au binaire iOS et protégés par des contrats asynchrones testés.
- Pages Support/Confidentialité bilingues, métadonnées boutique FR/EN, matrice TestFlight et manifeste de confidentialité iOS contrôlés localement.

Le projet est compilable sur toutes les cibles. Il n’est pas encore publiable en boutique : l’identité légale et la boîte support doivent être confirmées, puis les certificats de distribution, la notarisation macOS, la signature Windows, les produits et le leaderboard App Store Connect ainsi que les essais physiques restent nécessaires.

## Démarrage rapide

```bash
cd source/godot
./run-tests.sh
/Applications/Godot.app/Contents/MacOS/Godot --path .
```

La scène de démarrage est `main3d.tscn`.

La variante Web locale avec les outils de test se construit séparément et ne doit jamais remplacer `build-web/` :

```bash
cd source/godot
./build-web-admin.sh
python3 -m http.server 8000 --directory build-web-admin
```

Puis ouvrir `http://127.0.0.1:8000/?admin=1`, aller dans `OPTIONS → ADMIN` et saisir le code documenté dans `docs/ADMIN_MODE.md`.

Les variantes développeur natives se construisent séparément sur macOS :

```bash
cd source/godot
./build-native-admin.sh macos
./build-native-admin.sh ios --skip-tests
```

Elles utilisent le bundle isolé `com.m4d135.ricochey.admin`, compilent en Debug et restent locales. Elles ne remplacent jamais les sorties publiques `build-macos/` et `build-ios/`.

## Contrôles

- Souris : déplacer la raquette.
- `Q` ou clic : avancer/lancer.
- `S` ou clic droit : boost.
- `D` : basculer horizontal/vertical sur ordinateur.
- `OPTIONS → ADMIN` : ouvrir le panneau dans une build de développement autorisée (`F8` reste le raccourci).
- `M` : son oui/non.
- `5` : lancer le défi quotidien UTC.
- `Espace` : lancer, `P` : pause, `R` : rejouer.
- Mobile NORMAL par défaut : un doigt vise, deux avancent, trois boostent. En mode 1 DOIGT, maintenir le contact dirige et avance ; relâcher arrête immédiatement le couloir. Bouton ou double tap pour booster.

## Exports natifs

Depuis macOS :

```bash
cd source/godot
./build-native.sh all
./build-native.sh ios --skip-tests
./build-native-admin.sh all --skip-tests
```

`build-native.sh` valide les architectures, refuse toute ressource admin dans les paquets Release, compile le projet iOS public sans signature, crée les archives desktop et écrit leurs SHA-256 dans `source/godot/build/packages/`. `build-native-admin.sh` fait le contrôle inverse : les paquets macOS/iOS Debug doivent contenir les deux ressources Admin et conserver leur bundle distinct. Voir `docs/IOS_3D_BUILD_GUIDE.md` et `docs/NATIVE_RELEASE_AUDIT_2026-07-10.md` pour les étapes de signature et de publication.

Le diagnostic et la recette sur appareil commencent sans mutation par :

```bash
cd source/godot
./ios-device-qa.sh preflight
```

La variante iOS Admin peut ensuite être signée et lancée séparément avec `./ios-device-qa.sh run --admin --allow-provisioning-updates` ; l’inscription d’un nouvel appareil exige en plus l’option explicite `--allow-device-registration`.

Le smoke test du paquet Linux s’exécute dans un profil et un affichage isolés :

```bash
./qa/linux_native_smoke.sh --app /chemin/vers/Ricochey --output /chemin/vers/preuves
```

La matrice de captures du vrai bundle macOS s’exécute elle aussi dans des profils isolés :

```bash
./qa/macos_native_capture.sh --app build-macos/Ricochey.app --output /chemin/vers/preuves
```

## Documents principaux

- `docs/DESIGN_DOC.md` : design et identité du jeu.
- `docs/SCRUM_CONTINU.md` : backlog et revues de sprint.
- `docs/ADMIN_MODE.md` : accès local, outils, isolation et retrait du mode admin.
- `docs/STORE_CAPTURE_WORKFLOW.md` : répétitions locales, formats Apple et passage aux captures iOS/iPadOS signées.
- `docs/DESKTOP_NATIVE_QA.md` : smoke Linux, captures Metal macOS et matrice native macOS/Windows/Linux.
- `docs/IOS_DEVICE_QA.md` : préflight Xcode/signature/appareil, build signé opt-in et matrice de recette à preuves.
- `docs/PERFORMANCE_BASELINE_2026-07-10.md` : budget de rendu mesuré.
- `docs/APP_STORE_MONETIZATION.md` : modèle achat unique, intégration StoreKit et validation Apple restante.
- `docs/STOREKIT2_INTEGRATION.md` : contrat d’achat, sandbox local et validation Apple restante.
- `docs/GAME_CENTER_INTEGRATION.md` : leaderboard quotidien, file hors ligne et validation Apple restante.
- `docs/APP_STORE_SUBMISSION.md` : métadonnées, confidentialité, captures, matrice TestFlight et blocages de soumission.
- `source/godot/PLAN.md` : architecture et état technique du portage.

## Principe de développement

Le Web reste le laboratoire rapide. Les cinq plateformes utilisent le même `source/godot/core/`; toute divergence de système doit rester derrière `source/godot/platform/`. Une modification de génération n’est acceptée qu’avec mise à jour explicite des goldens et mesure de son impact gameplay.
