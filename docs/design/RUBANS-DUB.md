# Rubans Dub

Après le ramassage de la capsule verte de la Chambre de résonance, les
quatre parois de la coque se déplient comme deux tresses emboîtées. Le
damier suit les véritables sommets du sol. Une palette émeraude et or
circule dans la matière en profondeur ; pas d'affiche, d'objet devant la
bille, de flash ni de passe de rendu supplémentaire. Le gabarit jouable,
le contour des ouvertures et les règles de la capsule ne changent pas.
Confort ne construit aucune nouvelle forme et ne reçoit aucune coloration.

Pour le banc natif, lancer `--essai` de la version QA avec
`RICOCHEY_QA_POSE=dub-vol` (956×440) ou `dub-vol-compact` (440×680).
Le banc charge la vraie Chambre du Voyage et effectue une entrée normale
sur la vraie capsule, sans ajouter de bonus. Sans âge forcé il continue en
vol. Pour des images fixes, préciser `RICOCHEY_QA_MIRAGE_AGE`,
`RICOCHEY_QA_REFRACTION=non`, `RICOCHEY_QA_ILLUSION_SOL=non`,
`RICOCHEY_QA_MIRAGE_MULTI=oui`, `RICOCHEY_QA_VITRAIL_REACTION=non`.
Capturer pour chaque format `avant` à 0, `pic` et `temoin` à 1,6,
`mi-parcours` et `mi-temoin` à 5,4, `fin` à 12, puis
`confort-actif` et `confort-sec` en Confort à 1,6 s. Dans les deux
témoins optiques, désactiver le Dub visuel par `RICOCHEY_QA_DUB_VISUEL=non`.
Nommer `<paysage|compact>-<phase>/Pose-Unreal.png`, puis lancer
`ComparerDubVisuel.py`.

Les deux formats montrent plus de 63 % de l'image fortement distincte au
pic et à 5,4 s, à même carte, caméra et pose. Confort et avant/fin sont
identiques bit à bit. Les centres des billes sont exacts ; autour, aucun
canal ne varie de plus de 1/255. Cette recette Mac ne valide pas Windows.
