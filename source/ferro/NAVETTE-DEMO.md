# Premier plan de la Démo volontaire

La R-01 apparaît seulement après avoir cliqué volontairement sur « Démo ».
Le plan est strictement limité aux pas 52–116 du premier secteur (environ
une demi-seconde), puis reprend le cockpit. Le mode d'attente et le jeu
normal n'arment pas ce plan. Le modèle est un dessin seul, attaché à la
position avant réelle de la navette ; aucune nouvelle entrée, force,
collision, sauvegarde ou génération de circuit.

La vue extérieure est abandonnée pour le reste de la Démo si Confort,
pause, transition de secteur ou de plein écran, obstruction de la caméra
de référence, choc coque, bille collée ou insuffisance du dégagement.
Seuls les deux formats paysage testés 960×540 et 1100×690 (tailles
logiques, rendu 1×/2× correspondant) ont cette vue. La projection
ordinaire ainsi que la présentation et sa garde préexistantes sont
conservées en dehors de ce plan.

La recette `tests/OuvertureNavette.cpp` donne les états et empreintes
du parcours dans les deux formats, avec les cas annulés. En Metal QA :
```sh
RICOCHEY_QA=1 source/ferro/construire.sh /tmp/r01-demo
for mode in paysage hd confort portrait; do
    mkdir -p "/tmp/vues-r01/$mode"
    RICOCHEY_QA_OUVERTURE_NAVETTE="$mode" RICOCHEY_QA_CHOIX_VOL=demo \
      RICOCHEY_QA_DEMO_ENTREE=clic RICOCHEY_CAPTURES="/tmp/vues-r01/$mode" \
      /tmp/r01-demo/Ricochey.app/Contents/MacOS/Ricochey --essai
done
```
Le banc ouvre le pont réel, trouve le vrai bouton par hit-test, émet
un clic natif puis la touche Échap. Confort et portrait attendent
zéro plan extérieur mais le retour cockpit/titre. Le profil de
l'utilisateur et les niveaux ne sont jamais modifiés.

Vérification Metal à la souris : le premier plan est parti aux pas 53
et 52 en paysage et HD Retina, puis la coupe cockpit au pas 118. Dans
les deux contrôles négatifs, aucune image extérieure n'a été affichée.
Les quatre sorties Échap retournent au titre. La simulation indépendante
garde au moins 565 cm entre le nez du modèle et le premier sas pendant
la fenêtre autorisée. Ces essais courts n'incluent pas un nouveau contrôle
en temps réel des 180 secondes ni la cadence de chaque GPU.
