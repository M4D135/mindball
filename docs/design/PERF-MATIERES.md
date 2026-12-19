# FERRO macOS : spécialisation des matériaux opaques

Les variantes Metal de paroi, dalle et porte emploient des constantes de
fonction, mais le même source shader. Elles éliminent les chemins des
autres matériaux au moment de la compilation. L'ordre des objets, la
géométrie des portes et de l'onde, la composition HDR, le reflet de la
dalle, les cartes de matières et le MSAA ne sont pas modifiés. Les autres
matériaux et les passes transparentes restent sur le pipeline général.
Les GPU hors famille Apple7 continuent aussi d'utiliser le pipeline
général pour les trois matériaux. Le volume courbe de QA n'est pas activé
par ce changement.

## Recette de qualification

Construire une application QA. Relancer dans l'ordre actif, témoin,
témoin, actif, sans autre test GPU :

```sh
RICOCHEY_QA=1 bash source/ferro/construire.sh /tmp/ricochey-matieres
RICOCHEY_QA_CHOIX_VOL=voyage RICOCHEY_QA_MESURE=oui \
  RICOCHEY_QA_IMAGES=660 RICOCHEY_QA_STRESS_ARCADE=oui RICOCHEY_QA_CADENCE_MAX_MS=25 \
  /tmp/ricochey-matieres/Ricochey.app/Contents/MacOS/Ricochey --essai
```

Le témoin s'obtient avec `RICOCHEY_QA_VARIANTES_MATIERE=non`. Pour les
captures, employer `RICOCHEY_QA_POSE=cockpit-paysage`, `cockpit-compact`
ou `vitrail-paysage` et un `RICOCHEY_CAPTURES` distinct par passage.

Apple M5, 2 200 × 1 380, MSAA 4×. Chaque départ normal via le choix
Voyage du pont a suivi les mêmes 1 296 pas, 11 impacts, 8 bonus,
1 989,188 unités parcourues, 93 de score et 5 vies.

| Chemin | p95 GPU (ms), deux passages |
|---|---:|
| Général | 12,026 / 11,288 |
| Variantes | 10,994 / 9,580 |

630 images présentées à chaque passage, p95 de 16,667 ms, aucun
intervalle supérieur à 25 ms ni rendez-vous GPU perdu. Capture paysage
strictement identique ; en compact et au vitrail, un seul pixel change
d'un niveau sur 255 dans chaque image (arrondi de compilation). Pas de
mesure sur un autre GPU, à 1× MSAA, ni sur l'heure entière du Voyage.
