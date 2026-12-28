# Mindball · Les cinq lieux et leur personnage

Première scène de l’introduction, préparée avec Blender 5.2.5 et Cycles. Le fichier Blender contient les maillages, les matériaux, les textures, le squelette en pose, les caméras et les lumières. Les matériaux emploient des cartes de normales, des variations de rugosité et du relief. Le jean a aussi des plis géométriques.

## Personnage

Le corps est généré à partir du maillage humain de MakeHuman avec MPFB 2.0.18. Base, déformations, squelette et ressources système sont [sous CC0](https://static.makehumancommunity.org/mpfb/faq/can_i_sell_models.html). Les outils eux-mêmes ont leurs propres licences et ne sont pas inclus.

Le [paquet système MakeHuman CC0](https://static.makehumancommunity.org/assets/assetpacks/makehuman_system_assets.html) fournit la peau `middleage_caucasian_male`, les yeux `high-poly`, l’iris `brown_eye`, les sourcils `eyebrow001` et la tenue `male_casualsuit06`. L’[archive source](https://files.makehumancommunity.org/asset_packs/makehuman_system_assets/makehuman_system_assets_cc0.zip) a pour empreinte SHA-256 `b542127a8e25547c7c29c19f2d1d2adb9a664c80396ecd694095dbc8028a0107`.

La morphologie, les rotations du visage et des doigts, la pose, les motifs du crâne, du cou, des mains, des bras et des pieds, les plis et le traitement du coton sont propres à cette scène. Il ne s’agit pas du portrait d’une personne réelle.

## Mobilier et matières

Ces six modèles glTF et trois matières proviennent de [Poly Haven sous CC0](https://polyhaven.com/license). Les fichiers ont été vérifiés à partir du manifeste de chaque ressource.

| Élément | Crédits |
| --- | --- |
| [Cadre de lit](https://polyhaven.com/a/old_bed_frame) | Luca B |
| [Coussins](https://polyhaven.com/a/throw_pillows_01) | Serhii Khromov |
| [Lampe articulée](https://polyhaven.com/a/desk_lamp_arm_01) | Kuutti Siitonen et Yann Kervran |
| [Radiocassette](https://polyhaven.com/a/boombox) | Thomas Paul Mouilleron |
| [Plante en pot](https://polyhaven.com/a/potted_plant_01) | Rico Cilliers |
| [Baladeur](https://polyhaven.com/a/cassette_player) | Oday Abuzaeed |
| [Placage en chêne](https://polyhaven.com/a/mocha_oak_veneer) | Jenelle van Heerden |
| [Parquet](https://polyhaven.com/a/wooden_floor_02) | Charlotte Baglioni et Rico Cilliers |
| [Relief du lin](https://polyhaven.com/a/rough_linen) | colormass et Rico Cilliers |

La pièce, la fenêtre et la ville, les rideaux, le matelas, le couvre-lit, le meuble à disques et ses pochettes, les affiches, le casque, le tapis, la tasse et les motifs ont été modélisés ou dessinés pour cette chambre. Aucun autre modèle tiers n’a été utilisé. Ces éléments originaux de la chambre sont fournis sous [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/deed.fr). Cette indication ne change pas la licence du jeu ou de son moteur.

## Seconde version

Les dents, les nouvelles illustrations sur la peau, la lampe à lave et les immeubles éclairés sont des créations pour cette scène, également sous CC0 1.0. Les plis du jean sont sculptés dans le maillage. Le liquide et les phares ont des clés de mouvement aux images 1 à 221. Les deux caméras sont conservées dans le fichier.

## Les quatre autres lieux

Les modèles et les matières de ces quatre décors ont été créés pour Mindball dans Blender, sans autre ressource externe. Ils sont fournis sous [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/deed.fr), de même que les éléments originaux de la chambre.

- **Forêt** : arbres, fougères, clairière, tente, duvet, lanterne, amanites et lucioles.
- **Plage** : sable, vagues, îlots, cocotiers, planche, foyer, bois, coquillages et poste à cassettes. Ce poste est un modèle distinct de celui de la chambre.
- **Cercle** : tapis, tentures, vitrail, bougies, gong suspendu, bols, coussins et accessoires.
- **Salle de bains** : carrelage, sanitaires, fenêtre, miroir, tissus et accessoires.

Les mêmes maillages de personnage et les mêmes mouvements servent dans les cinq lieux. Chaque décor a ses cartes de relief et deux éclairages précalculés avec Cycles. Les deux points de vue de référence ajoutent du détail sur les surfaces visibles : la distance à la caméra permet d’écarter les points cachés. Le jeu dessine les triangles à chaque image et anime les matières dans Metal et Direct3D.
