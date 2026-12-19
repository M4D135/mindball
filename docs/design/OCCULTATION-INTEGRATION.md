# Candidat intégré, non activé

Les lots de service différé, d'extras au raccord, des 18 sphères fixes,
des 15 briques fixes et des quatre sphères à déplacement horizontal sont
réunis. Les trois branches géométriques restent exclusives. Une ambiguïté
de balayage n'ajoute pas de refus ; les formes non couvertes ne sont ni
assimilées à des blocs ni maquillées par un changement de pilotage.

Le banc de fusion rejoue les scénarios réels et contrôlés déjà connus.
Deux nouveaux témoins combinés, une sphère et une brique inclinées,
lient le faux renvoi refusé à un seul vrai manque et à un vrai service
suspendu. Dégager l'axe rétablit la vitesse historique. Le renvoi près du
même volume reste bit pour bit le témoin d'une salle sans obstacle.
Les données ont été testées sans fenêtre, ni modification du pilote Mac
ou de Windows, ni déploiement.

Sur 160 obstacles inclinés Voyage, 124 sont routés vers une forme traitée
(87 préexistants, 18 sphères fixes, 15 briques fixes, 4 sphères `move_x`).
Ce nombre ne certifie pas toutes les trajectoires. Les 36 autres sont
dans `OCCULTATION-HORS-PERIMETRE.tsv`, extrait d'une vraie traversée des
160 sections avec les mêmes packs. Détail : 6 sphères `move_y`, 4
`move_ab` ; 4 briques `move_x`, 7 `move_y`, 4 `move_ab` ;
5 bumpers fixes, 4 `move_x`, 2 `move_y`. Le maillage bumper contient
40 arêtes à plus de deux faces : aucune conclusion de solide ne découle
de sa boîte englobante ni d'une simple parité.

Les anciennes traces de Voyage demeurent des témoins précédents. La
qualification de ce candidat enregistre des commandes depuis le vrai
début, sans téléportation, bonus artificiel ni nombre de vies relevé.
Les reprises de trajectoire QA ne se trouvent pas dans le jeu humain
ni dans la démonstration livrée. Une certification de ces chemins
n'éliminerait ni les 36 exclusions, ni les limites de visibilité,
de sauvegarde, des modes Épisodes et de Windows.

## Résultat des bancs CPU

La suite Spark standard reste rouge : `Ferro.Parcours` (Épisodes
12/40/40 raccords au lieu des 49 attendus, Infini 52 identique), et
Voyage avec le pilote QA non réajusté. Les premiers nouveaux
enregistrements du Voyage s'arrêtent aux secteurs 52 (portrait,
320 portes, z 3398,24) et 49 (paysage, 306 portes, z 6846,56).
À commandes choisies identiques, ces deux premiers enregistrements
produisent les mêmes relevés à chaque pas sur le moteur intégré et le
témoin service/raccord : le planificateur change d'approche à cause des
nouveaux volumes qu'il essaie, pas parce qu'un renvoi légitime est
modifié au cours de leur exécution.

Vérification géométrique des refus : au t148052, le vrai maillage
`l50_o02` contient le point local (0,00420 ; 0,48926 ; 0,04268), à
1233,7583008 s. En paysage, le premier refus t132483 se situe dans
la sphère `l47_o10` à 1104,0167236 s, local
(−0,42302 ; −0,20748 ; 0,13021) ; le service serait lui aussi dedans.
Le plateau terminal paysage t133580 est un Brick mobile
`l47_o05` local (0,49520 ; 0,07780 ; 0,27451), à 1113,1583252 s.
Ce sont des volumes non inclinés du garde préexistant. Le contrôle
sur les vrais triangles retrouve la matière aux temps audités, pas
des refus dus aux seules boîtes englobantes.

Les fenêtres de qualification restent **uniquement QA**. Portrait :
depuis t147578, z2433,33, prévoir l'obstacle puis franchir en 686
commandes, 7→7 vies. Paysage : depuis t132159, z2854,17, lâcher
l'avance 48 ticks puis franchir en 1124 commandes, 9→9 vies.
Aucune perte ni manque dans ces deux fenêtres. Repartis du secteur 1,
les deux enregistrements continuent avec les entrées réellement
exécutées sur ces manœuvres, puis avec le pilote QA standard. Ils
terminent 160 secteurs et trois boss. Les rejeux **sans planification**
reproduisent des journaux identiques octet pour octet sur Spark GNU et
Mac Clang :

| Format | Commandes | Portes | Vies finales | Empreinte |
|---|---:|---:|---:|---|
| Portrait | 467585 | 1090 | 7 | 21065513c43d6eed |
| Paysage | 446859 | 1092 | 8 | e064df0f8158a7b3 |

Aucun renvoi opaque détecté dans le périmètre de l'audit courant.
L'audit des portes ne certifie pas les 36 volumes exclus ni un
balayage exhaustif de tous les autres contacts. Pas de rendu natif,
installation, changement de sauvegarde ou qualification Windows.
