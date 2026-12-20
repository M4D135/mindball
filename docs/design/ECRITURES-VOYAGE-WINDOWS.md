# Voyage Windows · Écriture des sauvegardes · 20 décembre 2026

**Candidat local c4a8c9a.** Le HP EliteBook X Flip G2i sous Windows a exécuté les deux versions de Voyage en fenêtre cachée avec Direct3D 11 sur texture. L’adaptateur déclaré à chaque essai est Intel Graphics 8086:B090, drapeaux 0 et niveau B000. La VM de la [CI 50602134983](https://github.com/M4D135/ricochey-pack/actions/runs/50602134983) utilise WARP 1414:008C. Les journaux du PC et de la VM restent séparés.

## Correction

Les points V3 atteints en vol passent sur un seul fil d’écriture dans l’ordre des sas. Chaque demande possède sa valeur et son prédécesseur attendu. Le fil du jeu peut avancer pendant la vérification, la synchronisation disque et le remplacement atomique. La création initiale et le renouvellement du Voyage restent synchrones, hors du vol. Les formats existants et la procédure de remplacement restent inchangés.

Le retour au titre, la reprise et la fermeture normale attendent les écritures nécessaires. En cas d’échec, les points dépendants sont abandonnés et l’interface signale une erreur. La lecture repart du dernier point validé. Un arrêt brutal peut perdre un point encore en attente. L’ancien fichier reste la référence tant que le nouveau point n’a pas été écrit. Si le système ne peut pas lancer le fil, la version de jeu conserve le chemin synchrone.

## Exécutables jouables sur le HP

Chaque parcours comprend une défaite à zéro vie dans le virage au pas 3 558, la reprise du sas 2, le sas 3 avec 5 vies au pas 4 434 et 15 min simulées après la reprise. Au total, 111 559 pas, 456 rendus sur texture, 31 changements de section et 28 reprises, jusqu’à la section 32. Les 68 relevés d’état concordent entre les quatre passages.

| Ordre | Source | Pas de changement de section le plus long | Reprise R la plus longue |
|---|---|---:|---:|
| 1 | a50719e | 70,06 ms | 10,71 ms |
| 2 | c4a8c9a | 0,80 ms | 13,79 ms |
| 3 | c4a8c9a | 2,31 ms | 20,15 ms |
| 4 | a50719e | 69,12 ms | 10,70 ms |

La durée du pas inclut la simulation, la demande de sauvegarde et le reste du traitement du jeu. R peut encore attendre le dernier point. Sur les quatre exécutions, les captures de fin de partie, de reprise et d’entrée sont identiques. Les images du milieu et de la sortie varient légèrement, y compris entre deux passages du même exécutable. Les relectures de texture peuvent durer plus de 650 ms et sont chronométrées séparément.

## Contrôles de sauvegarde

Le test de fichier natif sur le HP et en CI a bloqué une écriture, demandé trois sas rapprochés, rouvert le fichier et vérifié ses octets contre la référence synchrone. La fermeture avec deux points en attente attend les deux écritures. En interdisant le remplacement du fichier dans le répertoire d’essai, le test retrouve l’ancien point inchangé, puis une nouvelle sauvegarde réussit. La capacité de 160 demandes et le refus du dépassement sont testés en mémoire. Les quatre témoins de reprise V3 de la CI Windows sont identiques à ceux du Mac 03460bd, y compris après défaite et rechargement. Les 16 contrôles de caméra donnent les mêmes traces.

La caisse de la section 38 est un essai indépendant du parcours, avec approche imposée. L’aide est présente après la perte et après 20 pas, puis disparaît au service, au pas 21, à 7 vies. Le dernier point de la campagne reste intact. Les fichiers et le réglage de croisière du profil Windows du compte d’essai sont contrôlés avant et après. Les essais utilisent exclusivement les répertoires temporaires dédiés.

## Comparaisons instrumentées

Sur le HP avant correction, les 31 pas de raccord ont pris 1 697,98 ms au total, dont 1 691,75 ms dans le dépôt de la sauvegarde. La médiane du pas était de 65,37 ms. Dans une série complémentaire sur la même machine, la session distante a été interrompue après les deux passages sans délai ajouté. Leurs maxima de pas rapportés en sortie sont de 72,97 ms puis 2,88 ms. La dernière vérification de profil de cette série et les journaux des deux conditions à délai ajouté n’ont pas pu être récupérés. Les données complètes à délai ajouté ci-dessous concernent la VM. Les trois rapports physiques récupérés avant cette dernière série confirment chacun un profil inchangé.

Les quatre conditions de la VM ont la même empreinte des commandes, de l’état de la simulation et des points sérialisés sur 111 559 pas (`8312604041553814417`). Pour le disque lent, une attente de 100 ms est demandée avant chaque écriture. L’attente système effective figure séparément dans les journaux. Aucun délai n’est injecté dans la version jouable. Les 14 tests du candidat et les 6 tests de la version ordinaire ont réussi.

| WARP, 31 passages | Médiane du pas | Maximum du pas | Médiane de l’appel sur le fil du jeu | Médiane du dépôt hors délai injecté |
|---|---:|---:|---:|---:|
| Synchrone | 10,674 ms | 58,190 ms | 10,394 ms | 10,393 ms |
| En arrière-plan | 0,341 ms | 0,403 ms | 0,015 ms | 10,443 ms |
| En arrière-plan, disque lent | 0,290 ms | 0,340 ms | 0,016 ms | 10,159 ms |
| Synchrone, disque lent | 117,196 ms | 125,834 ms | 116,874 ms | 10,039 ms |

Le temps d’écriture reste du même ordre. Le gain mesuré vient du retrait de cette attente du fil de jeu aux sas. Le temps de dépôt comprend la vérification du point précédent, l’écriture, sa synchronisation et le remplacement atomique. Ces mesures n’isolent pas le coût de chaque opération du système de fichiers.

### Limites

Les tests s’exécutent hors écran, sans présentation, avec des commandes Win32 synthétiques et un mixage PCM sans sortie audio. Le pic antérieur de 235 ms sur la VM et le gel durable signalé sur PC ne sont pas reproduits. La fréquence des images réellement affichées, le rendu en session interactive, la manette et l’écoute physiques restent à vérifier. Les maxima de reprise et de relecture de texture interdisent de conclure à une cadence constante. L’application installée et les téléchargements publics sont inchangés.
