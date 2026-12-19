# Ramure transitoire sous capsule rouge

La capsule rouge choisie dans Voyage 75 laisse apparaître, dans le
deuxième sas, un reflet arborescent à dix nœuds. Les branches et le
croisillon du sommet évoquent un arbre symbolique sans afficher de
panneau, de symbole de menu ni de sculpture. La structure est déportée
dans l’épaule gauche de l’ouverture, loin de l’axe de passage ; ses
jonctions n’occupent pas le même plan de profondeur. Si elle ne tient
pas dans l’ouverture réelle avec une marge de 10 cm, elle n’est pas
dessinée. Confort ou tout autre bonus la rendent absente. La capsule
bleue et son œil ne sont pas modifiés.

Le test CPU `RamureSas` vérifie les capsules originales rouge et
bleue, le passage de la bille et de la coque au-delà du deuxième sas,
les dimensions portrait et paysage et l’absence en Confort.
Le banc natif `RICOCHEY_QA_POSE=ramure-vol` commence près du vrai
bonus, le collecte par l’entrée du jeu puis roule sans déplacement
artificiel de la porte ; `RICOCHEY_QA_RAMURE_TEMOIN=oui` coupe
seulement les filaments pour la comparaison. Les filaments sont
des volumes transparents sans écriture de profondeur. Aucune
modification de collision ou de shader.
