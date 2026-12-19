# Échelle de score FERRO

Les nouveaux départs de l’application Mac utilisent FERRO, sauf quand un
Voyage déjà commencé a été enregistré sous le barème historique. Une ancienne
reprise reste donc comparable à elle-même jusqu’à la fin. Il n’existe pas de
conversion des points sauvegardés.

| Action | Points FERRO |
|---|---:|
| Avancer | 1 par mètre |
| Volée de raquette | 2 à 6 selon le combo ; +6 si renvoi parfait |
| Porte | 23 à 35 selon le combo |
| Brique | 6 à l’impact, 12 à la casse |
| Bumper | 3 |
| Capsule | 10 |
| Temps restant en fin de section | 2 par seconde entière, maximum 50 |

Les points encore soumis à ×2 le sont comme avant ; ni la vitesse, ni le
report de temps, ni la durée ou les effets des capsules n’ont changé.

- Reprise Voyage v1 : points historiques, inchangés. Reprise Voyage v2 : points
  FERRO. L’aperçu préfère `Voyage-Prisme-FERRO2.sauve` et, en son absence,
  reprend `Voyage-Prisme.sauve` (qui reste lisible par l’ancienne application).
  Chaque partie écrit dans le fichier de son propre barème, uniquement aux sas.
  Nouveau Voyage FERRO n’écrase jamais le sas classique.
- Les records FERRO sont dans `Scores-FERRO2.txt`. Les anciens restent dans
  `Profil.plist`. Un ancien record ne devient pas un objectif FERRO. La
  progression débloquée est le maximum des deux registres.
- Le changement de barème est visible à l'écran de fin. Aucun fichier
  illisible n'est écrasé par une sauvegarde automatique.
- La simulation et les scénarios d'oracle utilisent encore explicitement
  l’ancien barème par défaut. L'application Mac sélectionne FERRO au départ.
  Aucun changement de canal de distribution ni nouveau binaire Windows.

## Comparaisons de jeu

Même partie et mêmes commandes du début à la fin, côte à côte, à 120 Hz.
Les cibles, ouvertures, événements, trajectoires, durées des pouvoirs, vies
et états de fin restent alignés. L'empreinte complète, score inclus, des
scénarios historiques ne change pas.

| Essai | Temps simulé | Portes | Oracle | FERRO |
|---|---:|---:|---:|---:|
| Début du Voyage | 300 s | 58 | 449 492 | 5 331 |
| Voyage complet, 160 sections, 3 boss | 3 658,85 s | 1 112 | 11 488 131 | 118 226 |

Le banc porte sur ce parcours reproductible, pas sur le score de tous les
styles de jeu. `tester.sh` compile et exécute les duels et le chapitre ;
exécuter en plus `test-PlaytestVoyage -4` (cinq minutes) et
`test-PlaytestVoyage -3` (jusqu'au générique) depuis le répertoire de tests.
Pour la migration app, `tests/RepriseNative.py` lance les vraies reprises
Metal avec un profil temporaire.
