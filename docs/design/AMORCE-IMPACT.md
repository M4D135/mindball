# Amorce visuelle des rebonds de paroi

Les portes et obstacles bénéficiaient déjà d'une lumière locale (75 ms de
montée). Le rebond latéral n'en déclenche pas : ses particules sont suivies
de l'onde dont le liseré démarre à zéro. Cette amorce ne duplique pas la lampe.
Sur la paroi réellement touchée, deux arêtes très brèves deviennent
réfléchissantes au premier rendu du même contact. Dose décroissante ;
extinction avant 58 ms. Ni passe, ni texture, ni source lumineuse ajoutées ;
pas de projection plein écran, pas de changement de la simulation. Les rebords
du sas et l'axe de la bille restent inchangés. Confort ne prend pas le chemin.

## Banc natif

Lancer depuis une compilation QA avec `--essai`,
`RICOCHEY_QA_MESURE=oui`, `RICOCHEY_QA_IMAGES=264` et envoyer
`RICOCHEY_CAPTURES` vers les six sous-dossiers :
- `actif` et `temoin` : `RICOCHEY_QA_CHOIX_VOL=voyage`,
  `RICOCHEY_QA_CAPTURE_FRONT=lateral`, `RICOCHEY_QA_FX=normal`.
- `confort-actif` et `confort-sec` : même vol en `confort`.
- `sas-actif` et `sas-sec` : `RICOCHEY_QA_CHOIX_VOL=infini`,
  `RICOCHEY_QA_CAPTURE_FRONT=ouverture`, `RICOCHEY_QA_FX=normal`.
- `RICOCHEY_QA_IMPACT_VIF=oui` pour l'amorce, `non` comme témoin. Ces
  deux modes neutralisent la phase audio asynchrone du banc pour ne
  comparer que le shader ; ils ajoutent les captures aux images +1/+2.
- Exécuter `ComparerAmorceImpact.py` sur la racine des six dossiers.

Rebond au pas 339, première image 181, coordonnées 384,08 / −165,06 / 1 473,67.
Le seuil de variation 24/255 couvre 3 126 pixels à cette image (0,10 % de
2200×1380) puis 2 646 et 2 740, tous sur le mur droit. À partir de +7 :
au plus un point d'illumination par canal dû à l'arrondi du shader.
Confort bit à bit. Sas Infini au pas 154, géométrie à l'identique et au
plus un point d'arrondi visuel, l'ouverture n'a pas changé.

234 présentations sous captures, 4× MSAA : p95 GPU 10,361 / 10,389 ms, sans
perte de présentation ; les extractions PNG bloquantes rendent inadéquat
le temps inter-image de ce passage pour juger de la cadence de jeu.
