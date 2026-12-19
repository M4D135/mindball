# Garde d'occultation — 18 sphères fixes inclinées

Ce lot reste isolé sur le candidat de remise en jeu. Il ajoute au garde
les 18 **sphères fixes inclinées**, pas leur boîte englobante ni une
sphère analytique lisse. L'export Metal comporte 9024 triangles, soit
48 bandes de latitude et 96 secteurs. La recette vérifie tous les
sommets à 0,000002 près en coordonnées normalisées, puis chaque facette.
Le balayage d'un segment emploie les plans de ces facettes, avec une
marge numérique explicite. Les sphères interne et externe ne servent
qu'au rejet ou à l'acceptation rapide des cas certains. Entre les deux,
les plans tranchent le frôlement. Les 14 sphères mobiles, 30 briques
inclinées et 11 bumpers restent hors de ce lot.

La recette compare un centre dans la matière, un vrai coin vide
de la boîte et un segment à l'intérieur d'une sphère lisse mais à
l'extérieur de la facette, y compris après transformation orientée.
Le test moteur sur les vraies commandes de Voyage paysage historiques
(section 34, l32_o00) garde exactement la prise t80983, avec la même
empreinte jusqu'à t80986. À t80987 le témoin sans ce lot annonce un
PaddleCatch, une nouvelle volée et +2375 cm/s ; le nouveau garde
empêche le faux renvoi. Il produit le manque normal et un service
légitime distinct à +1957 cm/s. Aucune formule de rebond valide,
hitbox de prise, sauvegarde ou géométrie visible n'est modifiée.
Le rejeu historique reste intact pour servir de témoin. Aucune
qualification exhaustive du Voyage ni aucun build pilote n'en découle.
