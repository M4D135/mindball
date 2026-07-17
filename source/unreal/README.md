# Ricochey — Unreal Engine 5.8

Ce dossier est la nouvelle base native de Ricochey. Linux/RTX sur `david-pc` est la version de référence ; macOS, Windows et iOS sont les ports produits à partir de cette base. Le projet Godot est conservé temporairement dans `../godot/` comme oracle de comportement et source de données pendant le portage ; il ne constitue plus le moteur cible.

## État du vertical slice

- projet C++ UE 5.8 compilé et packagé nativement sous Linux ;
- direction artistique synthwave 80 originale : palettes par épisode, arches octogonales instanciées, tubes cyan/magenta, grille perspective, surfaces miroir, étoiles et soleil rayé de menu ;
- tunnel néon natif et animation d'accueil, avec densité réduite automatiquement hors profil Ultra ;
- kit Blender déterministe importé en Static Meshes Nanite : sphère chrome lisse 80 cm, cadre de raquette carré 210 cm, pickup, cylindre, cône, pyramide et aimant courbe en deux matériaux ;
- raquette originale à quatre côtés continus avec vitre translucide ; balle chrome PBR à reflets Lumen/HWRT et éclairage local doux, sans tore, anneau géométrique, halo ni fantôme ;
- collision raquette/balle restaurée : la hitbox suit exactement la taille rendue, un raté coûte une vie, le god mode conserve les vies, et le retour imprime l'écart au centre de la raquette ;
- murs multi-ouvertures rendus correctement, silhouettes tournées fidèles aux collisions et liserés fins presque affleurants ;
- catalogue de 20 revêtements PBR originaux et reproductibles (acier, bois, verre, céramique, béton, cuivre, carbone, chrome, obsidienne et ors), soit 60 cartes BC/N/ORME 1024² ; un stage choisit une seule famille, commune à ses murs, ses portes et ses obstacles ordinaires, puis le stage suivant peut changer de matériau ;
- impacts propres à chaque famille de matériau et écho modulé par l'ouverture et la profondeur du couloir ;
- menu responsive wide/portrait limité à Épisode 1, Épisode 2, Épisode 3 et Infini ;
- packs d'épisodes fixés à 50 stages et Infini marqué procédural ;
- simulation à pas fixe 120 Hz avec replay déterministe ;
- clavier desktop : `Q` avancer, `S` boost, `D` basculer wide/portrait ;
- mobile Normal par défaut : un doigt vise une position absolue, deux avancent, trois boostent ; le réglage « 1 doigt » conserve la visée seule et affiche deux boutons maintenus AVANCE/BOOST, sans auto-run ; souris = visée absolue, clavier/gamepad = déplacement relatif ;
- options cliquables et persistantes : son, vibration, palette assistée, taille HUD, FX confort/neon, commandes, qualité et difficulté réelle ;
- éditeur Admin de développement : chaque ouverture d'un mur multi-trous se sélectionne, déplace, tourne, redimensionne, duplique et supprime séparément ; écrans, code, raccourci et god mode sont exclus ou neutralisés en Shipping ;
- 21 tests automatisés couvrent gameplay, collision attrapé/raté/god mode, déterminisme, contenu, passages, géométrie, parité visuelle déclarative, multi-ouvertures, meshes, surfaces et audio.

## Référence validée du 16 juillet 2026

Le dernier paquet Linux publié reste le **Shipping BUILD 150** produit sur david-pc. Sa chaîne avait régénéré les assets, validé Vulkan SM6, exécuté les tests alors présents, cooké l'IoStore et vérifié les 7 hashes du paquet. Un smoke réel avait affiché le menu du binaire packagé sur la RTX 5090. L'audit ciblé confirme l'absence des flags `RicocheyAudioQa`, `RicocheyCaptureSet`, `RicocheyCaptureExit` et des textes/symboles Admin propres au jeu.

La version **Development v21 courante** conserve la géométrie Godot de la boule et de la raquette, restaure leur vraie collision, ajoute les vrais volumes d'obstacles et d'aimant, puis pousse chrome, lumières, textures et reflets. Elle compile avec UE 5.8, passe **21/21 tests** et son rendu Vulkan RTX 5090 ne remonte aucune erreur de matériau. Elle n'a pas encore remplacé le paquet Shipping 150.

Les preuves visuelles courantes sont sous `out/qa/david-pc-ball-light-v21/`, `out/qa/david-pc-ball-light-v21-stage5/` et `out/qa/david-pc-godot-parity-v21-focused/`, avec l'oracle Godot sous `out/parity/godot-reference/`. Le dossier de reprise complet est `/Users/david/Desktop/project/RICOCHEY_CONTINUATION_2026-07-15.md` sur le Mac et `/home/david/Bureau/Projets/RICOCHEY_CONTINUER_ICI.md` sur david-pc.

## Compiler et tester sur david-pc

```bash
ENGINE="$HOME/Applications/UnrealEngine-5.8/UE_5.8"
"$ENGINE/Engine/Build/BatchFiles/Linux/Build.sh" \
  RicocheyEditor Linux Development "$PWD/Ricochey.uproject" -WaitMutex

"$ENGINE/Engine/Binaries/Linux/UnrealEditor-Cmd" "$PWD/Ricochey.uproject" \
  -unattended -nop4 -NullRHI -NoSound \
  -ExecCmds="Automation RunTests Ricochey; Quit" \
  -TestExit="Automation Test Queue Empty"
```

Pour un smoke audio automatisé réel en Development, le flag
`-RicocheyAudioQa -RicocheyAudioQaStage=50` démarre le stage demandé et maintient
l'avance afin de produire des impacts. Ce flag est exclu du Shipping.

## Compiler et tester sur Mac

```bash
ENGINE="/Users/Shared/Epic Games/UE_5.8"
"$ENGINE/Engine/Build/BatchFiles/Mac/Build.sh" \
  RicocheyEditor Mac Development "$PWD/Ricochey.uproject" -WaitMutex

"$ENGINE/Engine/Binaries/Mac/UnrealEditor-Cmd" "$PWD/Ricochey.uproject" \
  -unattended -nop4 -NullRHI -ansimalloc \
  -ExecCmds="Automation RunTests Ricochey" \
  -TestExit="Automation Test Queue Empty" -log
```

## Paquets natifs

- macOS arm64 : `Scripts/package_macos.command`
- Windows x64, depuis une machine Windows équipée d'UE 5.8 : `Scripts/package_windows.ps1`
- iOS : `Scripts/package_ios.command`; la création d'une IPA exige une identité de signature et un profil valides.
- Linux RTX 5090 de QA : `Scripts/package_linux.sh` depuis david-pc avec UE 5.8 natif.

Le packaging Linux régénère par défaut le kit 3D et les 60 cartes PBR, les importe, exécute toute la suite `Ricochey`, puis seulement construit le Shipping. Les variables `RICOCHEY_SKIP_3D_REBUILD=1`, `RICOCHEY_SKIP_SURFACE_REBUILD=1` et `RICOCHEY_SKIP_TESTS=1` sont réservées aux itérations locales déjà validées.

Après l'archive, le script déplace les symboles `.debug/.sym` dans
`out/unreal/linux-symbols`, audite automatiquement l'absence des identifiants
Admin/QA propres à Ricochey, écrit `SHA256SUMS` puis le vérifie immédiatement.
Le téléchargement joueur sous `out/unreal/linux` ne contient donc pas les
symboles de diagnostic volumineux.

Sur david-pc, `Scripts/install_unreal_linux.sh` valide l'archive Epic officielle, l'extrait dans
`~/Applications/UnrealEngine-5.8/UE_5.8` puis vérifie l'exécutable. Le mode QA
`-RicocheyCaptureSet -RicocheyCaptureExit` produit automatiquement huit captures sous
`Saved/Screenshots/RicocheyQA/` : menus wide/portrait, carte, éditeur, options, tunnel en avance/boost et gros plan de la balle de production.

Le profil `PC Ultra` se déclenche automatiquement sur RTX 5090/5080 ou avec `-RicocheyUltra`. Il active les réglages cinématiques, Lumen matériel, ray tracing, Nanite, VSM et volumétriques. DLSS 4.5, Frame Generation, Reflex et Ray Reconstruction sont activés si les plugins NVIDIA Win64 officiels sont chargés ; sous Linux, le repli reste TSR car le paquet NVIDIA UE 5.8 ne fournit pas de modules Linux.

Le paquet officiel NVIDIA UE 5.8 se prépare avec
`Scripts/install_nvidia_dlss_ue58.sh`. Il reste installé hors dépôt dans le
répertoire `Engine/Plugins/Marketplace` et son SHA-256 est vérifié. Les références
de plugins sont optionnelles et limitées à Win64 dans `Ricochey.uproject`, donc le
projet Linux ne prétend jamais activer DLSS.

Les archives sont écrites sous `out/unreal/` à la racine du dépôt et ne sont pas versionnées.

## Chaîne 3D

- `Scripts/build_3d_assets.sh` reconstruit le kit Blender natif, son aperçu et son manifeste contrôlé.
- `Scripts/generate_surface_textures.py` reconstruit les 20 jeux BC/N/ORME sans photographie source, avec manifeste SHA-256.
- `Scripts/import_surface_textures.py` importe les 60 cartes et impose sRGB/compression/masques adaptés dans `/Game/Ricochey/Art/Surfaces`.
- `Scripts/import_3d_assets.py` importe les FBX et impose Nanite dans `/Game/Ricochey/Art/Production`.
- `Scripts/prepare_rodin_static.sh` normalise un GLB/FBX Rodin autorisé avant import Unreal.
- `SourceAssets/README.md` documente les dossiers photo/Rodin, la provenance et les garde-fous de droits et consentement.
