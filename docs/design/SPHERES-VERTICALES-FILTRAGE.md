# Balayage dans le mouvement : six sphères verticales

Extension isolée après l'intégration qualifiée par relecture CPU
8c6e8f9. Seuls les cas inclinés rendus en sphère avec
`move_y` sont ajoutés : l24_o04, l25_o03, l40_o08, l42_o06,
l44_o04 et l45_o03. La même routine de balayage s'applique
au sinus horizontal et vertical ; le calcul vertical utilise
l'amplitude en unités du monde, sans l'échelle horizontale.
L'origine, la phase et le clamp restent ceux de
`EffectiveObstacleCenter`. Aucun changement de locomotion,
de formule de rebond, de service ou de rendu.

Cas contrôlé reproduit dans la vraie Partie sous Mac et GNU ARM :
les cinq anciens points du pas sont libres. Un intérieur des
vraies facettes est confirmé vers 0,000722758 s (fraction 0,086731,
point (0 ; 0 ; 803,7398) cm, centre mobile (0 ; −5,73720)).
Un unique PaddleMiss, sans faux PaddleCatch ni événement d'impact
fabriqué. Sur la même trajectoire déphasée, et sur la trajectoire
légèrement de côté, le retour légal reste identique au témoin
sans obstacle. Le temps indiqué est un témoin intérieur du
balayage, pas un événement d'onde ou un premier contact certifié.

La recette contrôle aussi la phase cosinus, l'inversion conjointe
d'amplitude et de phase, et le plateau correspondant au vrai clamp
en paysage, absent sur ce témoin portrait plus haut. La limite
reste 192 intervalles et profondeur 12 : sans point opaque
confirmé, un bord numérique ambigu conserve le comportement
précédent. Les deux journaux ciblés Mac/Spark sont identiques.
Aucun Voyage entier ni vieux rejeu relancé sous cette extension.

130 des 160 obstacles inclinés du Voyage sont routés vers une
forme traitée. Les 30 restants sont inventoriés dans
`OCCULTATION-HORS-PERIMETRE-MOVEY.tsv` : 4 sphères `move_ab`,
15 briques mobiles, 11 bumpers. Les 36 du document d'intégration
concernent l'étape précédente. Aucune présomption de solidité
des bumpers ni d'exhaustivité dans les limites du balayage.
Ni publication, installation, test natif d'image ou validation Windows.
