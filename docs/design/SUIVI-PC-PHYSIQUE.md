# Ricochey · vérification matérielle du 20 décembre 2026

## HP EliteBook X Flip G2i · Windows 11 Pro

Contrôles exécutés dans le dossier temporaire isolé du compte de recette. Vérification stricte des empreintes du serveur avant connexion. Aucun changement de politique Windows, de service, d’application installée ou de téléchargement public. Le contrôle avant et après porte sur les fichiers du profil Ricochey et le réglage de croisière du compte de test.

- Première exécution du kit a76b713. Sept contrôles réussis. Les tentatives de présentation en fenêtre cachée WARP et Intel échouent à CreateSwapChainForHwnd avec 0x887A0022 dans la session SSH 0. Aucun diagnostic sur un écran interactif ne peut en être tiré.
- [Candidat 9cd19c7 et CI Windows](https://github.com/M4D135/ricochey-pack/actions/runs/50596751941). Douze passages du kit hors écran réussis sur le PC physique. Le GPU de Virages est Intel(R) Graphics, vendeur 8086, modèle B090, pilote 32.0.101.8831, niveau D3D 11.0. Les 1 010 images de chaque vol matériel, en mode normal puis muet avec Confort, ont terminé sans lecture CPU ni appel Present. Le classique de ce kit ne relève pas encore son propre identifiant DXGI.
- Les 2 018 pas respectent les seuils Mac et Windows. Le premier écart numérique est la hauteur de l’ascenseur au pas 224, avec un écart maximal de 0,000003815 cm. Les 27 événements PCM ont le même type et le même pas. Manette simulée, pas d’écoute humaine.
- La comparaison stricte des huit images matérielles avec WARP échoue sur un pixel parmi 2 119 680. Au pas 144, le pixel (122, 91) appartient à la paroi sur WARP et au sas sur Intel. Les secondes exécutions reproduisent les images de chaque pilote à l’octet près. Les masques de la bille et de la raquette sont identiques pour les huit images. La cause précise de cet écart de bord reste à établir.
- La connexion s’est interrompue après archivage des captures, pendant une contre-vérification de la présentation directe du nouveau kit. Le contrôle de connectivité suivant n’a reçu aucune des deux réponses ICMP. Aucune conclusion sur la cause de l’indisponibilité.

## Sonde commune de la recette Windows

La [CI 50597548909](https://github.com/M4D135/ricochey-pack/actions/runs/50597548909) a vérifié le candidat 3ae9a60. Les deux modes ont relevé sur la même VM Microsoft Basic Render Driver, vendeur 1414, modèle 008C, drapeaux 0, LUID 00000000:00006570 pour la demande HARDWARE. Le classique a terminé le contrôle fonctionnel avec admissible_materiel=0. Virages a refusé cet adaptateur, sans repli. Avec WARP demandé explicitement, le pilote Microsoft est identifié avec des drapeaux à 2. Les 20 tests CTest sont passés sans exclusion.

Le PC ne répondait plus à la vérification de sa clé hôte après cette compilation. Le résultat Intel du parcours réel concerne 9cd19c7. Aucune preuve du modèle du périphérique classique sur le HP ne peut être déduite des journaux de Virages. Le critère de réutilisation figure dans [FERRO-CONTROLE-DXGI.md](FERRO-CONTROLE-DXGI.md).

## Mac M5 · présentation Metal

Les deux passages sans cache documentés dans SUIVI-ECRAN.md sur la branche Mac restent séparés, avec 33,33 ms à l’entrée et 16,67 ms à la reprise. Une troisième série, en 1 280 × 828 sur batterie, a livré cinq passages complets, chacun contrôlé sur les 2 018 pas. Les temps ci-dessous sont des intervalles entre deux présentations successives.

| Passage | Cache | Entrée | Reprise | Intervalles au-dessus de 25 ms |
| --- | --- | ---: | ---: | ---: |
| A1 | Désactivé | 50,00 ms | 16,67 ms | 1 |
| B1 | Activé | 33,33 ms | 16,67 ms | 1 |
| A2 | Désactivé | 50,00 ms | 16,67 ms | 1 |
| B2 | Activé | 16,67 ms | 16,67 ms | 0 |
| A3 | Désactivé | 50,00 ms | 33,33 ms | 3 |

Le verrouillage a interrompu B3. L’échantillon est incomplet. Des transferts Windows ont eu lieu en parallèle. Pas de conclusion globale sur le cache. Les nombres de dépassements hors écran de 1/60 s passent de 30 à 40 sur Metal et de 42 à 52 sur WARP pour 3 030 images par condition.

La prochaine série Mac utilise le même exécutable, avec l’ordre A1 B1 B2 A2 B3 A3 A4 B4. Le lecteur et l’ordre équilibré sont testés sur données synthétiques. La série sur écran reste à exécuter sur un Mac libre. Le kit est sur la branche codex/virages-mesure-equilibree, source 199b268.

## Contrôles restants

Vérifier le classique sur le PC avec la sonde d’adaptateur, puis la chaîne de présentation des virages dans une session interactive. Mesurer la cadence affichée, contrôler les commandes physiques, le son et la reprise du profil en jeu. Les essais humains et la distribution Mac avec Developer ID et notarisation sont distincts de ce lot.
