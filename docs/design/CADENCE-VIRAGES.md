# Ricochey · mesures du 20 décembre 2026

Les branches codex/virages-cadence-mac (7325ee6) et codex/virages-cadence-win (bd588b2) instrumentent les candidats locaux b7be1c3 et 4c06b8f. Les deux ZIP du candidat initial ont gardé leur empreinte. Aucun changement du jeu installé ou des téléchargements.

## Temps par image hors écran

| Exécution | Médiane ms | 95e centile ms | 99e centile ms | Max ms | Au-delà de 16,67 ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Metal M5, 1 | 3,934 | 9,175 | 10,187 | 34,455 | 2 / 1 010 |
| Metal M5, 2 | 3,252 | 5,811 | 8,465 | 32,689 | 2 / 1 010 |
| Metal M5, 3 | 3,190 | 4,456 | 5,790 | 32,132 | 1 / 1 010 |
| Windows Server 2022, WARP logiciel | 6,327 | 8,996 | 10,999 | 34,119 | 1 / 1 010 |

Les dépassements se concentrent sur l’entrée (image 1 sur Mac) et la reprise (image 262 sur Mac et Windows). Aucun autre dépassement. Le GPU Metal seul reste sous 7,38 ms. Avant d’optimiser le démarrage, isoler le coût du témoin QA, qui reconstruit aussi le parcours. Sur Windows, la création du rendu à l’ouverture du menu précède la mesure.

Chaque exécution garde toutes les images, deux pas de 1/120 s par image sauf un pas au raté et à l’arrivée. Le temps total inclut les événements simulés, la simulation avec son témoin, la trace, le rendu et la synchronisation. Metal attend le GPU en 1 280 × 828. Direct3D 11 WARP travaille en 640 × 414 avec lecture CPU et copie GDI en fenêtre cachée. Les configurations diffèrent. Aucune mesure de présentation à l’écran, de fréquence soutenue en partie ou du GPU du PC de Francis.

Les 2 018 pas de chaque passage Mac reproduisent la référence. La trace Windows respecte les seuils. Premier écart à l’ordre 224 sur Y de l’ascenseur, maximum 0,000003815 cm. Même perte, reprise explicite et arrivée. Plaque et coque ont franchi le dos de l’ascenseur. Ces deux compteurs mesurent un franchissement, sans prouver un choc.

## Son et commandes

- Mac, 15/15 tests du moteur audio, synthèse, impacts, mixage, filtres, stéréo et phase. Tests PCM et effets réussis, dont un seul son du sas aval. Tests CPU rejoués avec les exécutables de la base locale. Aucune écoute.
- Mac, jeu local hors écran avec événements clavier internes, options, confort, pause, reprise et croisière à 525 unités/s. Manette simulée en 440 × 680 et 1 100 × 690, Infini, Démo, Aide, Options et Voyage 160, commandes maintenues et gâchette. Le premier essai sans RICOCHEY_QA_VOYAGE_LONG ouvrait le scénario court de test et échouait à l’image 64. Les deux formats passent avec le paramètre prévu, sans modifier l’assertion.
- [CI Windows](https://github.com/M4D135/ricochey-pack/actions/runs/50557531094), six tests standard réussis, dont les 25 contrôles XInput simulés, la perte de focus et la conservation du Voyage. Menu Virages vérifié par messages Win32 cachés.
- Virages utilise clavier et souris. Les tests de manette concernent les modes classiques. Le passage des contacts spécifiques de Virages au mixeur et la prise en charge de la manette dans ce parcours restent à réaliser et à qualifier.

## Reproduction

Dans source/ferro, suivre VIRAGES-LOCAL.md et ajouter RICOCHEY_QA_CADENCE=1 à l’environnement de la recette du menu. Omettre RICOCHEY_CAPTURES pour la mesure Metal. Utiliser la procédure du workflow ricochey-virages-local.yml pour WARP. Depuis la racine du dépôt, lancer les contrôles suivants avec les journaux produits.

```sh
python3 docs/design/CadenceVirages.py metal1.log metal2.log metal3.log cadence.log
python3 source/ferro/tests/ComparerRaccord.py metal1.log cadence.log
```

Pour les contrôles Mac séparés, conserver --essai et RICOCHEY_QA_HORS_ECRAN=oui sans activer le parcours automatique. Utiliser RICOCHEY_QA_CLAVIER=oui, puis ajouter RICOCHEY_QA_VERIF_CROISIERE=oui et RICOCHEY_QA_VOYAGE_LONG=oui pour la croisière. Pour la manette, utiliser RICOCHEY_QA_VOYAGE_LONG=oui avec RICOCHEY_QA_MANETTE=compact puis paysage, sans le paramètre clavier.

## Étapes ouvertes

La tentative SSH stricte vers 192.168.1.99 a expiré après 25 s sans résultat exploitable. Aucun accès Windows matériel confirmé. Restent les essais humains sur les deux machines, la fréquence affichée et les transitions, le son entendu et sa synchronisation, les périphériques physiques, le parcours avec reprise du profil classique après fermeture. Il reste à signer la distribution Mac avec Developer ID et à la notariser. La signature ad hoc locale a été vérifiée.
