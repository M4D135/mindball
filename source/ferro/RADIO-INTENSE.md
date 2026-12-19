# Timbres des capsules Brume et Colle

Les deux effets réarrangent le signal existant, sans ajouter de note
et sans toucher à la sortie ni au tempo. Brume met en avant une bande
de résonance et des reflets différents entre les deux oreilles.
Colle utilise des passages de bande plus longs : les deux côtés
échangent lentement leurs retards, de sorte que l'étirement reste
reconnaissable sans accélérer la partition. Les indices historiques
de spectre et l'arrangement Ganja sont conservés.

Le filtre n'est alimenté que par une vraie capsule ; un accent visuel
de jeu seul n'envoie aucune dose. Chaque écho lit une mémoire du signal
sec, sans réinjection. En Confort, y compris si on l'active pendant
l'effet, la sortie est identique au sec dès le premier échantillon.

## Niveaux constatés au mixeur (sans périphérique)

Deux binaires de `tests/RenduMirages.cpp`, chacun lié à son mixeur
(le pilote 41 `7f8c926` et le candidat), ont reçu les mêmes événements.
Pour reconstituer le test, utiliser le banc courant des deux côtés
avec les sources `Son.cpp`, `MirageSon.hpp` et dépendances de chaque
témoin. Écrire les `.f32` et journaux selon
`<fog|glue>-<actif|sec|confort|non-pris|confort-chaud>-<version|temoin>`.
Pour `ganja`, `slow` et `fast`, seul le mode `actif` est requis.
Lancer ensuite `python3 source/ferro/tests/ComparerRadioIntense.py DOSSIER_PCM`.
Les WAV mettent le pilote en premier puis le candidat, au niveau réel.

| Capsule | Énergie (A/B) | Énergie latérale/centrale | Crête pilote → candidat | Écart A/B |
| --- | ---: | ---: | ---: | ---: |
| Brume | −0,12 dB | +14,86 dB | −15,02 → −14,83 dBFS | −3,30 dB |
| Colle | −0,33 dB | +3,70 dB | −14,92 → −14,71 dBFS | −6,43 dB |

Les phases de transport, Ganja/dub, Slow et Fast sont identiques bit à
bit. Le test vérifie les deux témoins non collectés, Confort à chaud et le
retour naturel exact au sec. L'énergie de l'attaque de service reste
proche du pilote (−0,27 dB Brume, +0,03 dB Colle). Ce sont des mesures
du PCM, pas une écoute sur enceintes ni une garantie de perception
pour chaque installation.
