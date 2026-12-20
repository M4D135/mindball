# Ricochey · Suivi des demandes de jeu

**20 décembre 2026. Le gel prolongé sur Intel reste non reproduit et non résolu.** L’arrêt d’Effacement 6, les échecs au sas 29 et l’attente d’écriture ont chacun une explication vérifiée. Aucune ne suffit à expliquer le gel signalé.

Ces preuves concernent **Voyage C1**, avec profils de test séparés. Ces deux candidats et la préversion publique portent le même numéro 0.1.9 build 54. La préproduction 0.1.10 (55) est distincte. Les résultats restent attachés aux commits testés.

| Plateforme | Référence C1 | Portée des preuves |
|---|---|---|
| Mac | `bdf97585c1ec` · CI 50674584621 | 25 contrôles en CI. Client extrait testé en Metal hors écran. |
| Windows | `481fb033e6c9` · CI 50674582186 | 8 contrôles de campagne et 7 du client en CI avec rendu logiciel WARP. Accueil, reprise et cockpit du client extrait aussi testés sur Intel en fenêtre cachée. |

## Parcours et progression

| Demande | Résultat vérifié | Épreuve restante |
|---|---|---|
| Voyage, rythme et score | 160 sections, 1 204 portes, 3 boss, 18 km. Les 60 min à 5 m/s excluent arrêts et turbo. Deux anciennes simulations Mac ont atteint HORIZON. Les deux C1 atteignent la section 31 après défaite et reprise, au pas 73 054 avec 13 026 points et six vies. | Jouer jusqu’à la fin sur chaque machine. Chronométrer le parcours, vérifier boss, score et reprise. |
| Effacement 6 | `EffacementCockpit` suit quatre cibles, une cible puis les 72 pas d’ouverture. Le message disparaît au déverrouillage. Trois langues, deux formats, Normal et Confort, captures CoreGraphics, WARP et Intel. | Vérifier en partie que l’arrêt est compris et que bille et consigne de service restent lisibles. |
| Pilote de Voyage au sas 29 | Les deux plateformes passent 360 déphasages jusqu’à la section 31 à 1 280 × 828. Le pilote anticipe avec les commandes ordinaires. L’avance maintenue échoue encore au pas 57 261. Aux décalages 0 et 262, les points V3 concordent entre sondes Metal et Intel. | Refaire le passage en portrait, avec d’autres reprises, puis poursuivre au-delà de 31. |
| Démo et visée | La Démo joue Infini puis revient au titre après 21 600 pas accélérés. Les deux visées litigieuses concordent. Sur 20 scénarios Mac et Windows, 6 316 événements et 1 893 contacts concordent malgré 472 empreintes binaires différentes dans les scénarios 12 et 16. | Suivre ces écarts. Observer trois minutes à vitesse réelle, plans extérieurs et retour au cockpit compris, puis comparer le profil témoin. |
| Infini | Les essais antérieurs couvrent 4 096 graines et 2 048 raccords au moteur. Les démonstrations C1 suivent des trajets déterminés. | Comparer les routes, les ouvertures et les rythmes sur plusieurs graines, dont Syncope. Relever répétitions et impasses en partie longue sur les deux plateformes. |

## Mouvement et perception

| Demande | Résultat vérifié | Épreuve restante |
|---|---|---|
| Bille, virage et caméra | Seule la section 2 de [Voyage](VOYAGE-VIRAGE.md) reçoit les deux arcs horizontaux et la bille en XYZ monde. Sur les deux systèmes, `BilleVirageVoyage` contrôle 637 pas libres en courbe. `VueAxeVoyage` relève zéro dérive latérale et zéro recul sur 16 passages en sections 2 et 8. | Contrôler la visée et le fondu aux portes en changeant de format, avec et sans turbo. |
| Quatre directions et ascenseur | Les quatre directions ont leurs essais isolés Metal et WARP. Le [parcours local](VIRAGES-LOCAL.md) combine gauche, montée et ascenseur. Les 2 018 pas incluant le raté au pas 521 et la reprise concordent. | Intégrer ces mouvements à la campagne avec contacts, bonus et reprise. Rejouer sans pilote avant activation. |
| Obstacles et service | Sur les deux systèmes, `ColleSolide` bloque 260 pas devant un montant par format. `ServiceCaisseVoyage` reproduit en section 38 une perte, 20 pas d’attente puis la relance hors de la caisse. | Forcer le passage en boost, déplacer la raquette et resservir. Élargir aux formes inclinées, obstacles mobiles et balles supplémentaires aux raccords. |
| Vantaux du sas mobile | Le satin a été qualifié séparément en Metal et WARP, Confort inchangé. Les correctifs Mac `8d1a140` et Windows `8c28db0` sont absents des deux C1 cités. | Comparer après intégration, à l’arrêt et en mouvement. Vérifier coins, ouverture libre, face arrière et absence de poutre parasite. |
| Impacts et décors | Sur Mac, un rebond au pas 339 produit trois fronts sur le mur et le plafond. Windows prévoit les captures `Onde-Reelle` en recette étendue. | Rejouer la même frappe oblique avec témoin sans impact. Comparer source unique, propagation, reflets, eau et végétation. |
| Collecte, visions et Confort | Sur Mac, `LootRaquette` vérifie la prise unique bille et raquette et le refus derrière une caisse. `PresentationLoot` teste les collectes dans plusieurs formats des deux côtés. | Comparer silhouettes, choix rouge et bleu, relief et durée après une vraie prise. Vérifier la lisibilité et la neutralité de Confort à trajectoire égale. |

## Commandes, continuité et performance

| Demande | Résultat vérifié | Épreuve restante |
|---|---|---|
| Accueil, verre et orientation | Mac centre le portrait et restaure le paysage par clic ou D. Sur Windows, D lance la Démo au titre. Le redimensionnement Win32 conserve le monde du départ et la visée normalisée. | Vérifier sur écran les commandes indiquées et la lisibilité en petit format. Préserver le raccourci de Démo existant si une bascule dédiée est ajoutée sur Windows. |
| Manette et son réactif | Entrées simulées GameController et XInput. Le [banc Virages](MANETTE-SON-VIRAGES.md) retrouve 27 événements audio aux mêmes pas. Silence des effets en pause, au titre et en mode muet. | Tester une manette physique, la perte de focus et la reprise. Sur le même passage Dub de Résonance, comparer déformation et battement audible puis revenir en Confort. Consigner uniquement un décalage perceptible et reproductible. |
| Sauvegarde et zéro vie | Mac relit le point V3 après défaite et franchit le sas 3. Windows écrit dans l’ordre. En CI et sur Intel avec `ae8f489`, le retard injecté de 1,2 s laisse la fenêtre réactive. R ou T attend le résultat. Un refus préserve l’ancien point. | Rejouer répétitions, nouvel essai et fermeture pendant l’écriture. Relancer sur copies de profils antérieurs et comparer section, vies, score, horloge, polarité, bouclier et options. |
| Gel et cadence de Voyage | Une sonde Intel antérieure a tenu 108 000 pas sans panne injectée. Deux vols ciblés donnent un premier `Present` vers 330 ms, puis au plus 32,13 ms entre fins de dessin. Ces temps et les captures Metal hors écran ne mesurent pas la cadence affichée. | Mesurer l’affichage en vol sur les deux systèmes. Si le gel revient, conserver le journal local borné `--diagnostic-gel` pour distinguer pompe Win32, simulation, disque, rendu et `Present`. |
| Cache des virages et FERRO | Le [banc hors écran](PICS-VIRAGES.md) réduit les pics ciblés mais dépasse plus souvent 1/60 s sur 3 030 images par condition, de 30 à 40 sur Metal et de 42 à 52 sur WARP. Deux passages affichés Mac sans cache sont valides. | Équilibrer les passages affichés avec et sans cache. Vérifier l’adaptateur DXGI obtenu pour chaque mode, Intel 8086/B090 et WARP séparément. Écarter le périphérique logiciel 1414/008C même si la demande indique HARDWARE. Qualifier les procédés réutilisables avant transfert à FERRO. |

Signature, notarisation, mise à jour, archives et fiche publique relèvent des contrôles de livraison. Ce relevé ne vaut ni validation bêta ni autorisation de diffusion.
