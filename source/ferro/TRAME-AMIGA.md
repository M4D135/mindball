# Trois silhouettes dans les premières salles du Voyage

Sources d'inspiration : le catalogue Crystal d'Infogrames de 1990
([page éditeur](https://www.mocagh.org/miscgame/infogrames-catalog2.pdf#page=16))
et les captures du jeu original fournies dans `reference_captures_original`.
Les captures montrent un contraste clair entre la masse et le vide :
cloison qui part d'un bord, chaussée basse ou haute, deux vantaux
horizontaux et montant vertical. C'est l'inverse d'un anneau lumineux
isolé. Nous retenons cette lecture sans importer les images, les
maillages, la palette, ni les tracés d'origine.

Le pilote 45 garde à l'ouverture six cibles à effacer, puis aligne
surtout des ouvertures entières rectangulaires alternant avec ronds,
triangles et losanges. Ce lot ne change ni l'ouverture initiale
ni les autres secteurs :

- **Voyage 3**, deux panneaux d'angle opposés, tôle froide et mate.
  Les deux découpes rejoignent un vrai bord ; le bonus Agrandissement
  reste à sa place et a été effectivement pris dans les deux parcours.
- **Voyage 4**, deux vantaux bronze face mate, fente horizontale mobile.
  Seule la hauteur du passage varie ; le col reste franchissable.
- **Voyage 5**, montant graphite clair et deux ouvertures latérales sur
  toute la hauteur. Il n'y a pas de maillage superposé derrière le pilier.

La matière de face est distincte du rail et a une faible réponse
métallique. Le relief de la lèvre vient de l'épaisseur des mêmes cloisons.
Les portes, leur masque visuel, le test bille et la coque utilisent
les mêmes trous calculés : aucune exception aux collisions, même
en aperçu, et aucune modification du moteur de la bille.

`TrameAmiga` vérifie 109 616 points face/collision dans trois formats et
32 phases. Trois passages ciblés par commandes légales constantes
depuis des reprises sont inclus (sans appel au pilote). Deux parcours
assistés, depuis le vrai début, ont franchi cinq raccords sans perdre de
vie ni renvoyer une bille au travers d'une face opaque. Une commande
constante ne suffit pas pour tous les obstacles dans tous les formats ;
ce n'est pas une qualification humaine de toute la campagne.

Pour les images A/B QA : `RICOCHEY_QA_POSE=trame-amiga
RICOCHEY_QA_STAGE=3` (ou 4, 5), lancement `--essai`.
`RICOCHEY_QA_TRAME_TEMOIN=oui` coupe exclusivement cette variante.
Ce sont des poses de rendu; le franchissement est prouvé séparément
par les vraies commandes, pas par la pose.
