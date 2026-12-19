# Réalisation de la Démo Ricochey

Le bouton Démo lance la partie Infini normale depuis une graine fixe. Le
réalisateur lit ce vol après chaque pas : cockpit, poursuite, caméra
latérale puis poste de passage ancré dans le couloir. Il ne pilote ni la
bille ni le vaisseau et ne touche pas aux collisions ou aux points.

Les impacts, les rebonds, les ramassages et les visions reprennent la
priorité au cockpit. Une coupe est refusée si la navette sort du cadre ou
si une porte ou un obstacle peut masquer le vaisseau. Les plans extérieurs
sont réservés au paysage ; en portrait ou Confort, le cockpit reste stable.

La coque extérieure est placée 195 cm derrière la vitre de jeu (la
raquette). La distance reste fixe même quand le boost change la focale.
Les garde-fous utilisent la boîte réelle du modèle. En cockpit on ne
dessine pas de seconde navette devant le joueur.

Tests CPU : PresentationFidele compare chaque pas à un vrai Infini avec
les mêmes entrées ; RealisationDemo compare des vols avec et sans caméra,
vérifie l'enveloppe derrière la vitre, les trois angles en paysage et le
repli. OuvertureNavette conserve le témoin historique de l'ancien plan.

Pour vérifier une vraie présentation sur Metal, dans une session de test
ouverte, compilez la version QA puis lancez le vrai bouton par la recette :

```sh
RICOCHEY_QA=1 source/ferro/construire.sh /tmp/r01-demo
mkdir -p /tmp/vues-r01
RICOCHEY_QA_FILM_VRAI=oui RICOCHEY_QA_CHOIX_VOL=demo \
  RICOCHEY_QA_DEMO_ENTREE=clic RICOCHEY_QA_DEMO_COMPLETE=oui \
  RICOCHEY_CAPTURES=/tmp/vues-r01 \
  /tmp/r01-demo/Ricochey.app/Contents/MacOS/Ricochey --essai
```

Le son de recette est muet ; aucun profil joueur n'est ouvert. Le journal
indique les coupes, le retour au titre après 21 600 pas et la capture de
chaque angle dans Film-0.png à Film-3.png. Cette recette visuelle n'est pas
un test de cadence.
