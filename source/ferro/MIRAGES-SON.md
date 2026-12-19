# Mirages sonores sans masquer les commandes

Le mixeur reçoit six textures : Brume/Fog (réfractions croisées), Colle
(étirement), Ralenti (écho feutré au temps), Accélération (grain syncopé),
Percée (résonance courte pointée), Jumeau (réponses gauche/droite). Les
autres capsules gardent leur fonctionnement sonore précédent. Les voix et
partitions sont synthétisées par le jeu, sans nouvel échantillon externe.

Le passage d'une capsule ne remplace ni la musique, ni les percussions et
indices de jeu : les voix de service et d'impact gardent leur branche sèche
et ont priorité pendant leur attaque. Les délais lisent seulement un
historique **sec**, sans réinjection. Ils suivent les subdivisions de la
mesure réellement fournie au mixeur, ou une pulsation stable si la musique
est coupée. Le même limiteur de sortie reste en place. Confort coupe le
mirage échantillon pour échantillon, y compris au moment du changement.
Aucun réglage système, appel à un périphérique ou IR externe n'est requis.

## Recette reproductible hors périphérique

Depuis la racine du dépôt, sur le Mac :

```sh
f="$PWD/source/ferro"
g="$(mktemp -d)"
m="$f/heritage/moteur"
python3 "$f/niveaux.py" "$g"
clang++ -O2 -std=c++20 -ffp-contract=off -DRICOCHEY_QA=1 -DUE_BUILD_SHIPPING=0 \
  -I"$f" -I"$g" -I"$m/Public" "$f/tests/RenduMirages.cpp" \
  "$f/Simulation.cpp" "$f/Niveaux.cpp" "$f/Partie.cpp" "$f/Son.cpp" \
  "$m/Private/RicocheyAutoPilotBrain.cpp" -framework AudioToolbox -o "$g/rendu"
for k in fog slow fast; do
  for c in sec actif confort; do "$g/rendu" "$k" "$c" "$g/$k-$c.f32"; done
done
python3 "$f/tests/ComparerMiragesSon.py" "$g" "$g/extraits"
```

La recette reçoit un événement physique PowerUp dans un sas de test,
utilise l'enveloppe et le vrai mixeur de l'app, ajoute ses vrais repères de
service et exporte 13 s de PCM stéréo à 48 kHz. L'exécution ne lance pas
AudioQueue et ne prend pas le premier plan. Si des captures de la version
pilote 31 sont fournies sous les noms `fog-ancien.f32`, `slow-ancien.f32`,
`fast-ancien.f32`, le script compare aussi cette référence et constitue
un extrait WAV « ancien, pause, nouveau » sans renormaliser. À défaut,
l'extrait utilise le même signal sec comme témoin.

Ce n'est pas une écoute subjective ni une qualification haut-parleurs /
casque : on contrôle l'amplitude, le tempo des échos, les durées, le
contournement Confort et les voix directes.
