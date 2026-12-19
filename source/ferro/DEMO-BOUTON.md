# Démo du bouton : 180 secondes sans sortie passive

Le bouton « Démo » lance le parcours de présentation à 120 pas/s,
plafonné à 21 600 pas. Il est distinct de l’ancien cycle d’attente
(45 secondes, rotation des niveaux Unreal), qui n’est pas déclenché
automatiquement au titre de production.

Le build 31 arrêtait le vol demandé dès que sa fenêtre perdait le
focus. Un événement de molette, un glissement de souris, un bouton
secondaire, un front de direction de manette ou une touche répétée
pouvait également faire revenir au titre. La recette intégrale
précédente protégeait notamment la perte de focus et la molette
uniquement dans le binaire QA, donc ne couvrait pas ce comportement.

Le bouton maintient désormais la présentation en cas d’entrée passive.
Sortie explicite : clic principal, Échap (appui neuf), B ou Menu sur
manette. Les raccourcis du système restent disponibles. La garde des
murs, les rebonds, la perte éventuelle de vie et le temps du parcours
ne changent pas. Une perte/fin réelle de partie ou un blocage de la
garde conserve la sortie de sécurité. Ni invulnérabilité ni virages
ajoutés. L’ancien cycle d’attente conserve ses gestes d’arrêt.
