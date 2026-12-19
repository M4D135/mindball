# Jalon bêta de Ricochey

Le Mac est la version pilote. « Bêta » désigne une version jouable de bout en
bout et qualifiée sur les deux plateformes, pas la démo, ni un changement de
badge sur le site. Les téléchargements publics restent des préversions tant
que les critères ci-dessous ne sont pas remplis.

| Vérification | Critère de passage | Preuve actuelle |
|---|---|---|
| Voyage complet | 160 sections, trois boss, une fin, aucun franchissement illégitime. Durée à vitesse normale mesurée. | Deux relectures déterministes complètes réussies (61 min environ). Une partie humaine complète sur Mac reste à faire. |
| Démo et collisions | Même physique que le jeu, trois minutes puis retour au titre ; aucune écriture de progression. | Démo native Mac observée jusqu'au retour : 21 600 pas. Les essais FERRO de collision restent distincts de cet essai. |
| Reprise | Quitter après un sas, relancer et retrouver la section, le score, les vies, la polarité, le compteur de simulation et le bouclier. Pas d'écrasement d'un fichier invalide. | Recette native Mac à deux processus, plus un témoin illisible. |
| Infini | Pas de motif répétitif court ni de couloir impossible ; démarrage lisible sur une série de graines et de formats. | Sas de départ rendus plus tolérants : 4 096 graines et 2 048 raccords au moteur. L’équilibrage avec des joueurs reste à vérifier. |
| Jeu et confort | Clavier, souris et manette physique ; lisibilité de la bille ; ondes et bonus distincts ; transitoires audio et visuels réglables et confort vérifié. | Manette simulée sur Mac ; présence physique et écoute à vérifier. |
| Windows et tenue de cadence | Même contenu et mêmes règles ; installer, lancer, reprendre et jouer sur le PC réel, avec mesures d'images et vérification audio. | Direct3D logiciel WARP seulement ; la parité matérielle est encore à démontrer. |
| Distribution | Installer, mettre à jour et récupérer après un échec depuis les paquets exacts, sans perdre les sauvegardes. | Pas de signature commerciale ni de notarisation vérifiées. |

## Vérification de la mise à jour Mac, pilote 27

Le binaire du pilote installé a été copié sous le nom de distribution
`Ricochey.app` et comparé octet pour octet. La recette hors ligne a
appliqué le ZIP dans un répertoire temporaire, vérifié le remplacement,
puis restauré l’ancienne copie. Elle a rejeté une empreinte erronée, une
taille annoncée incorrecte, une version différente et une entrée ZIP
sortant de son dossier. Aucun changement dans le jeu installé.

Cette preuve porte sur le mécanisme de mise à jour, pas sur la
distribution commerciale : le précontrôle direct rejette la signature
ad hoc du pilote. Le paquet final devra porter une signature Developer ID
Application et passer Gatekeeper et la vérification du ticket Apple.

## Référence visuelle et cadence Mac, pilote 25

Mesures natives Metal sur Apple M5, sans écriture de PNG. Trois poses
fixes dans le jeu, après 30 images d’amorce ; pas un test de la cadence
d’un Voyage en mouvement, ni une qualification de machine modeste.

| Pose | Résolution du rendu | Présentations | p95 GPU | Intervalle maximal |
|---|---:|---:|---:|---:|
| Atelier magnétique | 1100 × 690 | 660/660 | 4,682 ms | 16,668 ms |
| Bassin abyssal | 1100 × 690 | 660/660 | 4,272 ms | 16,667 ms |
| Alternateur | 956 × 440 | 660/660 | 2,379 ms | 16,667 ms |

Rejouer les trois poses sur le binaire QA, sans activer les captures :

```sh
for pose in atelier bassin alternateur; do
  RICOCHEY_QA_MESURE=oui RICOCHEY_QA_IMAGES=690 RICOCHEY_QA_POSE="$pose" \
    "$app/Contents/MacOS/Ricochey" --essai
done
```

## Recette native de reprise

Cette recette utilise un profil temporaire distinct de la sauvegarde du joueur.
Le premier processus joue jusqu'au deuxième sas et vérifie ce qu'il vient
d'écrire. Le suivant passe par l'action Voyage du titre et compare l'état au
fichier avant la première image de vol. Le fichier doit rester strictement
identique. Un fichier volontairement tronqué ne doit ni reprendre ni être écrasé.

```sh
sortie=$(mktemp -d /tmp/ricochey-beta.XXXXXX)
RICOCHEY_QA=1 bash source/ferro/construire.sh "$sortie"
caffeinate -ud python3 source/ferro/tests/RepriseNative.py \
  "$sortie/Ricochey.app/Contents/MacOS/Ricochey"
```

Ne pas confondre cette recette avec une validation humaine du Voyage complet
ou avec une comparaison matérielle Windows.

## Cadence en mouvement, pilote 27 (Metal, Apple M5)

Machine : MacBook Air Apple M5, GPU 10 cœurs, 24 Go, macOS 27.2.1 ;
binaire QA du build 27, base `f413207`.

Ces essais repartent du pont, avec audio et réglages par défaut ; le niveau
avance et ses collisions sont actives. Les mesures recueillent les instants
présentés et la durée GPU après 30 images d’amorce ; aucune capture PNG, aucun
profil joueur, aucune autre instance du banc en parallèle. Le seuil de recette
est fixé à 25 ms pour détecter les doubles intervalles à 60 Hz. Ce seuil est
un critère du banc, pas une limite garantie sur toutes les machines.

- Infini : deux passages du même début avec la graine QA 2. La graine d’une
  partie publique reste aléatoire.
- Démo : vraie entrée Tab puis Entrée, retour naturel au titre en fin de vol.
  Le banc QA compte les images effectivement soumises pendant la démo, pas
  celles qui suivent la fermeture, et note les raccords traversés.

```sh
sortie=$(mktemp -d /tmp/ricochey-cadence.XXXXXX)
RICOCHEY_QA=1 bash source/ferro/construire.sh "$sortie"
app="$sortie/Ricochey.app/Contents/MacOS/Ricochey"
for passage in 1 2; do
  caffeinate -di env RICOCHEY_QA_MESURE=oui RICOCHEY_QA_CADENCE_MAX_MS=25 \
    RICOCHEY_QA_CHOIX_VOL=infini RICOCHEY_QA_MUSIQUE_INFINI=oui \
    RICOCHEY_QA_IMAGES=1260 "$app" --essai
done
caffeinate -di env RICOCHEY_QA_MESURE=oui RICOCHEY_QA_CADENCE_MAX_MS=25 \
  RICOCHEY_QA_CHOIX_VOL=demo RICOCHEY_QA_DEMO_ENTREE=clavier \
  RICOCHEY_QA_DEMO_COMPLETE=oui "$app" --essai
```

| Vol à 2200×1380, MSAA 4× | Présentées / soumises | p95 image | Max image | p95 GPU | Intervalles >25 ms |
|---|---:|---:|---:|---:|---:|
| Infini, passage 1 | 1230/1230 | 16,667 ms | 16,669 ms | 14,709 ms | 0 |
| Infini, passage 2 | 1230/1230 | 16,667 ms | 16,667 ms | 15,973 ms | 0 |
| Démo, 180 s | 10781/10781 | 16,667 ms | 16,668 ms | 15,411 ms | 0 |

La Démo fait ses 21 600 pas à 120 Hz, traverse 11 raccords (secteurs 1 à 12)
avec la physique active et revient naturellement au titre. Aucun rendez-vous
GPU sauté sur les trois volées.

Les deux passages Infini jouent 2 496 ticks et produisent les mêmes 9 contacts,
deux ateliers et deux ponts musicaux. Le p95 GPU du deuxième passage est proche
du temps disponible par image à 60 Hz. Ce résultat valide les deux passages
mesurés, pas le Voyage humain d’une heure, tous les motifs d’Infini, ni
l’endurance sur Windows ou sur une machine plus modeste.
