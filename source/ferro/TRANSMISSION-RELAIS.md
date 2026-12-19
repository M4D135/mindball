# Transmission musicale de la Salle relais

Dans cet atelier d'Infini uniquement, la première vraie traversée de sas ou
prise de capsule appelle la « Transmission ». Le fond Bande cède sur la
prochaine mesure à la batterie Cathode et à une phrase synthétique originale.
Le retour se fait aussi sur une mesure, sans changer l'accord, le tempo, ni
l'horloge des effets visuels. Les accents ponctuels des rebonds et collectes
restent actifs. Une seconde traversée n'allonge pas la phrase ; sortir de la
section ou rentrer au titre annule sa demande. Ni physique, ni niveau,
ni sauvegarde, ni Ganja ne sont modifiés.

## Vérification hors sortie audio

```sh
f=source/ferro
d=/tmp/essai-ricochey-relais
"$f/tester.sh" "$d"
b="$d/tests-ferro"
c++ -std=c++20 -O2 -ffp-contract=off -pthread -DRICOCHEY_QA=1 -DWITH_DEV_AUTOMATION_TESTS=1 -DUE_BUILD_SHIPPING=0 \
    -I"$f" -I"$f/heritage/moteur/Public" -I"$b" \
    "$f/tests/RenduRelais.cpp" "$b"/{Simulation,Niveaux,Partie,Pilote,Son}.o \
    -o "$d/rendu"
for cas in actif temoin; do
    "$d/rendu" "$cas" "$d/$cas.f32" >"$d/$cas.log"
done
python3 "$f/tests/ComparerRelais.py" "$d"
```

La graine 27 et le sixième secteur ordinaire (index 5) produisent un vrai
franchissement au tick 334. Le témoin désactive cette modulation seule :
pilotage, couche de vitesse et ponctuations du jeu identiques. Le comparateur
vérifie la même trajectoire, les mêmes phases de transport, l'absence de
saturation et la même sortie avant/après la phrase. Le WAV met le témoin
d'abord, le candidat ensuite. Le banc n'ouvre pas le périphérique audio.
