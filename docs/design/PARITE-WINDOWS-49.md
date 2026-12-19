# Port Windows 49 : visions longues et relief des solides

Référence de ce lot Mac : 1fe4f32. Noyau Effets et tests partagés :
16 visions optiques gagnent 3,5 s ; enveloppe de l'audio gardée à la durée
précédente. Aucun changement de prise/physique ni de contenu.

Direct3D ajoute la même ondulation de matière aux obstacles et faces
planes du sas, sans déplacement de leurs sommets, ni modification du
stencil, de la caméra ou du HUD. Le port distingue les faces terminales par
leur normale et leur profondeur plutôt que par l'attribut tangent Metal.
Le relief des parois augmente de 14 %. La réfraction est renforcée hors de
la réserve de visée Windows existante (le rayon intérieur de .300 est gardé,
plutôt que le .226 du pilote). Le pas maximal reste borné par la distance
aux masques de la bille, du cadre et des ouvertures.

Le test de fenêtre vérifie les 16 durées et la queue visuelle sans son.
Les captures existantes gardent leurs témoins Fin/Confort, sans raccourcir
les assertions de pixels protégés. Sans nouvelle passe ID et rendu WARP,
ni exactitude de silhouette en sortie HDR, ni égalité de matière Metal
ne sont revendiquées.
