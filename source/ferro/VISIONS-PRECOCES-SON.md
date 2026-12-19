# Premiers mirages sonores du Voyage

Vie (sillage clair), Multi (trois reprises gauche/droite/centre),
Agrandissement (ouverture large et grave) restent les trois bonus
d’origine. Le filtre ne démarre qu’après le vrai événement PowerUp.
Il ne change ni les notes ou le tempo, ni les bonus de simulation.
Confort restitue exactement le signal sec, y compris si activé en cours.
Le son d’action reste majoritairement sec et aucune source système ne change.

Compiler RenduMirages selon MIRAGES-SON.md (ajouter Portes.cpp et Progression.cpp
à la recette actuelle), puis rendre les cinq modes `actif sec confort
confort-chaud non-pris` pour `life multi bigger`, et `non-pris` pour `fog`.
Rediriger chaque stdout dans `nom-mode.log` et exporter dans `nom-mode.f32`.
Lancer `python3 source/ferro/tests/ComparerVisionsPrecoces.py REPERTOIRE WAV`.

Parcours CPU sans saut ni altération niveau, pilote d’origine et avance,
1100×690 : Vie au pas d’entrée 3853 (32,1 s), Multi 4865 (40,5 s),
Agrandissement 6212 (51,8 s). Ces temps sont propres à cette conduite,
pas une durée minimale. Le mix PCM démarre à sec et place l’événement
observé à t=1 s pour aligner les comparaisons. Différence de -7,63 / -7,59 /
-7,91 dB par rapport au fond sec ; variation d’énergie moyenne de -1,65 /
-0,81 / -1,80 dB ; plus haute crête -13,70 dBFS. Différence entre
signatures de -6,01 à -6,95 dB. Retour transparent octet à octet,
même transport et aucun effet dérivé d’un simple accent visuel.
Pas de validation subjective sur enceintes ni de sortie AudioQueue.
