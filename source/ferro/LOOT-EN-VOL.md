# Loot en vol : prototype Infini
Essai CPU sur 07a2b3a. En QA seulement : RICOCHEY_QA_LOOT_EN_VOL=1
Démo et Voyage standards intacts. Inspiration déclarée :
le Light Corridor pour l'esprit, pas une affirmation de ses règles.

Le rayon de collecte est celui de la bille plus un noyau de 16 cm.
Le premier contact du vrai segment balaie en XYZ ; la raquette et la
primaire collée ou en service ne collectent pas. Une extra libre peut
collecter. Le noyau de scène est réduit à 74% de la taille visible.
Les pas discontinus (choc, service, changement de secteur) sont
volontairement écartés. Le pas continu juste après le vrai rebond est
collectable, jamais le chord entre poses de résolution. Ceci laisse
un manque de couverture si une collecte est valable dans la portion
avant ou après impact du même pas ; aucune prétention de swept 3D complet.

Graine et index génèrent des positions stables et différentes. On exclut
longitudinalement les sas et les rayons conservatifs des cargaisons,
en laissant 68 cm de distance et 180 cm aux raccords. Si 128 essais ne
donnent aucun emplacement, le loot disparaît du prototype (aucun ballast
contraint dans un mur). Deux sections déterministes : leur aperçu et
leur reconstruction directe sont identiques. Infini ne possède pas de
checkpoint persistant à migrer. Dans ce premier lot, l'apparence a été
vérifiée dans le code de scène, pas en rendu Metal.

Panel 128×8 : 384 positions sûres, toutes différentes vs seconde graine.
Cas réels moteur : raquette seule, colle, vol 2950 cm/s, vraie dalle,
prise sur retour légal, vraie Multi puis extra seule, choix exclusif.
3 essais de 180 s avec vrai pilote non modifié : il franchit 13/14/13
secteurs dans les deux variantes, mais prend 5/5/5 objets legacy contre
1/0/0 en vol et finit 6/5/5 vies contre 9/9/9. Aucun déploiement.

## Port Voyage : contrat de reprise proposé, pas implémenté ici
Garder les reprises V1/V2 exactement dans leurs fichiers et règles actuels.
Une **nouvelle partie** doit choisir explicitement la variante et créer un
checkpoint V3 distinct (graine entière + révision de placement + barème +
numéro/position autorisés par le format actuel). Échec de lecture de V3
ne doit ni modifier un original ni tomber silencieusement sur V1/V2.
La génération doit se faire avant aperçu/payload lors du passage et lors
de la reprise, au même index et avec la même graine ; vérifier octet par
octet les positions avant/après un vrai checkpoint, et non le même écran.
Fixer la révision générateur dans la sauvegarde pour pouvoir reprendre
une variante même si son algorithme évolue. Laisser quantitativement à
part le classement pour que la difficulté n'invalide pas les records.

Garder en placement authentique les bonus scénarisés (clés de boss,
choix rouge/bleu, sas/prisme obligatoires), et ne jamais changer un
Voyage commencé. Prochaine barrière : vraie Démo qui sait aligner la
bille pour une collecte sans commande privilégiée, puis deux Voyages
entiers rentables en vies et difficulté. Vérifier également l'impact
du même pas par une trajectoire scindée avant intégration générale.

## Candidat Windows

Le port apporte le noyau portable, la taille spécifique et les bancs
CTest. Le menu Windows public et le stockage Win32 ne proposent pas
encore la variante : il reste à installer un troisième fichier
atomique, brancher ses actions séparées et tester démarrage/retour/
reprise depuis le vrai accueil. La Démo ordinaire reste inchangée ;
seule la recette QA utilise `RICOCHEY_QA_DEMO_LOOT=oui`.

### Candidat produit Windows

Les vraies entrées Infini et Démo activent la collecte par bille, sans
variable de test. L'édition de la vitrine lit le gabarit Win32 avant
démarrage, comme le Mac. Changer la taille pendant la Démo ne remplace ni
le niveau ni les capsules déjà prévues pour le gabarit de départ. Le
banc fixe exige quatre prises sur chacun de ses huit formats ; la
recette fenêtre redimensionnée vérifie la continuité, notamment les
prises Bouclier et Brume avant le changement à 90 s.

Le Voyage de production et ses reprises V1/V2 restent au système
classique. Voyage V3 et ancienne Démo témoin restent QA, sans nouveau
menu, aucune migration, aucun accès supplémentaire aux fichiers existants.
