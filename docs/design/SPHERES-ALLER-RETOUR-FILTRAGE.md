# Balayage des quatre sphères inclinées aller-retour

Candidat isolé après 9efb580, sans installation, déploiement ni test complet
du Voyage. Aucun changement de trajectoire, de rebond valide, de scène ou
d'événement d'impact. Ce contrôle empêche seulement de reconnaître un renvoi
de raquette à travers un volume opaque qui occupe réellement sa position.

- Les quatre variantes inclinées sont `l20_o03`, `l38_o09`, `l49_o09`,
  `l50_o08`. Les autres formes ne sont pas incluses. Restent 26 volumes
  inclinés non couverts par la qualification : 15 briques mobiles et
  11 bumpers, détaillés dans le TSV SPHERES.
- La vraie géométrie est évaluée à son temps physique par
  `EffectiveObstacleCenter`. Les bornes de culling suivent l'interpolation
  des extrémités clampées : vitesse maximale 1,5 fois la corde sur le temps
  de traversée (borne de SmoothStep), sans saut aux pauses, inversions et
  cycles. Les bornes n'autorisent jamais un refus à elles seules : un point
  strictement intérieur au maillage à son temps est nécessaire. Budget
  borné (192 intervalles, profondeur 12) ; absence de preuve = ancien
  comportement. Un service immobile est contrôlé à l'instant de placement.
- Témoin contrôlé, volontairement rapide, sur les mêmes règles et le vrai
  pas de jeu : les cinq anciennes positions d'échantillonnage sont libres,
  mais un point intérieur est trouvé à t=0,000576146 s, fraction 0,069138,
  XYZ=(0, 0, 803,7926) cm, centre=(-5,13921, -2,51374) cm. C'est l'instant
  d'une preuve intérieure, pas le premier temps absolu d'impact ni une
  onde. Dans Partie : zéro Catch, un Miss, zéro faux impact. Déphasé à
  commandes identiques et frôlement hors matière : un Catch, zéro Miss,
  trajectoires strictement identiques au témoin sans obstacle.
- Tests supplémentaires sur le retour, cycle avec phase négative, durée
  positive trop courte (clamp 0,1 s), pauses et inversions avec extrémités
  en bordure, parcours nul et intervalle long plafonné. Les anciens
  témoins X/Y sont reconduits.
