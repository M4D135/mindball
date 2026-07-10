# Baseline performance Ricochey — 10 juillet 2026

## But et protocole

Le banc `source/godot/tests/qa_render_profile.gd` charge la vraie scène 3D, démarre une démo au stage 8, chauffe le renderer pendant 3 s puis mesure 8 s. Les mesures ci-dessous utilisent Godot 4.7, Metal/Forward+ et un Mac Apple M5. Elles servent à comparer les builds entre eux ; elles ne remplacent pas un profilage WebKit/iOS sur appareil physique.

Scénario de référence desktop : fenêtre 1280×720, audio Dummy, même stage et mêmes durées. Le p99 mesure la durée sous laquelle restent 99 % des frames.

| Profil | État | FPS moyen | Frame p99 | Draw calls | Primitives | Mémoire vidéo pic |
|---|---:|---:|---:|---:|---:|---:|
| QUALITÉ | avant build 134 | 59,2 | 19,10 ms | 61 | 13 919 | 252,92 Mo |
| QUALITÉ | build 134 | 59,3 | 17,41 ms | 61 | 13 919 | 252,92 Mo |
| FLUIDE | avant build 134 | 59,3 | 18,06 ms | 61 | 13 532 | 185,98 Mo |
| FLUIDE | build 134 | 59,2 | 16,67 ms | 61 | 5 210 | 185,98 Mo |

Le build 134 réutilise neuf `ImmediateMesh` au lieu de recréer neuf ressources par frame. En FLUIDE, la sphère chrome passe aussi de 96×48 à 32×16 segments : −61,5 % de primitives dans le scénario, sans toucher à la physique ni au profil QUALITÉ.

## Référence portrait mobile

Sur une fenêtre 390×844 en FLUIDE, le même banc donne : 116,8 fps de marge sur le Mac, p95 9,09 ms, p99 11,46 ms, 61 draw calls, 5 127 primitives et 165,47 Mo de mémoire vidéo. La capture Metal conserve la lecture du tunnel et de la bille ; le crénelage supplémentaire reste cohérent avec un mode nommé FLUIDE.

## Budget automatisé

`platform/performance_budget.gd` applique au scénario FLUIDE :

- frame p99 ≤ 20 ms ;
- draw calls moyens ≤ 70 ;
- primitives moyennes ≤ 6 000 ;
- mémoire vidéo pic ≤ 200 Mo.

Le dernier échantillon portrait passe les quatre seuils. Le JSON de `qa_render_profile.gd` inclut désormais `budget.pass` et les causes précises en cas d’échec.

## Décisions produit

- Web tactile inconnu, ancien iPhone et Android non identifié démarrent en FLUIDE.
- Un appareil explicitement reconnu haut de gamme peut démarrer en QUALITÉ.
- Web desktop et versions desktop natives gardent QUALITÉ par défaut.
- Le choix manuel reste prioritaire et persistant.

## Limites et prochaine validation

`Performance.TIME_PROCESS` varie avec le threading et la synchronisation de Metal ; il est conservé dans le JSON à titre diagnostic mais exclu du verdict. La mémoire statique du moteur n’est pas directement comparable entre macOS, WebAssembly et iOS.

À faire avant release : profiler un iPhone d’entrée de gamme et un iPhone récent pendant 15 minutes, vérifier température/throttling, frame pacing WebKit, mémoire réelle Xcode et coût des captures de `ReflectionProbe`.
