# Sons d'impact au raccord

Le contact conserve son secteur d'origine, son matériau et la géométrie
utile au son. Après un changement de section, ce ne sont donc pas les
indices graphiques désormais réinitialisés qui commandent les voix.
Il n'y a qu'un routeur des impacts directs : au plus une voix de sas
et une d'obstacle par pas. Les événements physiques, points, dégâts
et rebonds restent inchangés. Les autres sons du même pas restent libres
(service, jingle de raccord, etc.).

`tests/RaccordAudio.cpp` reproduit le même contact au plan 2 500 cm en
section active et en aperçu, mute la musique et lit le vrai PCM du mixeur,
sans ouvrir de périphérique. Témoin b6c4905 : crête sas .1724891 / 0.0000000,
brique .1441181 / 0.0000000 (actif / aperçu). Candidat : .1724891 / .1724891
et .1441181 / .1475854, une seule requête directe dans chaque cas.

Les témoins supplémentaires vérifient le véritable ramassage Pierce
(casse +100 Oracle, pas de rebond), la vraie bille supplémentaire
de Multi (seule l'extra rebondit), et un sas heurté au pas exact où
le moteur avance de section. Chaque cas met exactement une voix
d'impact en file avec PCM non nul. Aucun changement de son de capsule,
de tempo ou de volume global. Aucun périphérique physique testé ici.
