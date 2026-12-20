# Ricochey Virages · état au 20 décembre 2026

Candidats locaux séparés de la 0.1.9 build 54. Aucune installation, aucune publication, aucune modification de moteur ou de progression. Les archives publiques Mac b7a946b et Windows c2c764b relues par HTTPS ont les mêmes tailles et les mêmes empreintes SHA-256 que lors de la distribution. Les options de recette Virages sont absentes des exécutables publics.

## Windows · chemin Direct3D

- Source [a76b713](https://github.com/M4D135/ricochey-pack/commit/a76b713602d6e48e69b3caf81450203964a52a1a) sur codex/virages-dxgi. [CI Windows Server 2022](https://github.com/M4D135/ricochey-pack/actions/runs/50593489459) réussie. Le kit comprend 56 fichiers contrôlés, dont les 55 ressources identiques au kit précédent.
- En jeu local, `--virages-gpu` demande D3D11 HARDWARE, interroge le périphérique créé et journalise le nom DXGI, le LUID, le vendeur, le modèle, les drapeaux et le niveau. Refus d’un périphérique signalé logiciel ou distant et du Microsoft Basic Render Driver. Aucun essai WARP de secours. Le lancement ordinaire utilise WARP explicitement identifié. Les deux chemins dessinent dans une surface DXGI dédiée au vol. La résolution interne reste de 640 × 414 avec les matériaux diagnostiques.
- La VM a accepté la demande HARDWARE, puis a fourni Microsoft Basic Render Driver, vendeur 1414 et modèle 008C, malgré des drapeaux à zéro. Le candidat a refusé cet adaptateur et terminé le test avec le code 2. Le test classique de la même VM a annoncé « materiel » sans vérifier le modèle. Ce libellé ne suffit pas pour qualifier le jeu classique. L’ancien kit 69ef69c reste exclusivement WARP pour Virages.
- Sur WARP, 1 010 appels Present par parcours en fenêtre cachée, zéro relecture CPU, puis une présentation avec synchronisation activée à la réouverture. Les huit images RGB capturées sur demande correspondent octet pour octet au témoin, avant bandeaux. Les huit images WARP historiques correspondent au kit précédent. Aucun nombre d’images affichées par seconde n’en est déduit.
- Les 15 passages du kit étendu ont réussi, ainsi que les 6 contrôles classiques et les 14 contrôles spécifiques aux virages. Le fichier témoin et le réglage de croisière de la VM sont intacts. Le profil temporaire du parcours reste absent. Voir [la recette PC](RECETTE-PC-VIRAGES.md).

## Mac et parité

- Source [3a803a0](https://github.com/M4D135/ricochey-pack/commit/3a803a01afe674df31c971654dac058a2a000069) sur codex/virages-presentations-mac. Les builds locale et standard sont compilées. La signature ad hoc du kit extrait est vérifiée. Les huit captures Metal hors écran sont inchangées. Le profil du joueur, le binaire et le fichier Info.plist de l’application installée ont gardé leurs empreintes. Les options de mesure sont absentes de la build standard et de l’installation.
- Les 2 018 commandes correspondent, avec un raté au pas 521 puis 1 497 pas après reprise, quatre services, trois prises et le passage de l’ascenseur. Le premier écart numérique reste la hauteur de l’ascenseur au pas 224. L’écart maximal de hauteur atteint 0,000003815 cm, dans les seuils existants. Les 27 événements audio ont le même type et le même pas sur les deux systèmes. Crêtes PCM inchangées sur chaque plateforme, silence en pause, au titre et en mode muet avec Confort.
- Mac verrouillé. Aucune mesure affichée exécutée. La recette sur la branche Mac enregistre les notifications presentedTime sur demande, avec six passages alternés et arrêt du seul processus de test au retour de l’utilisateur. Le lecteur a été testé sur séries synthétiques et le mélange des modes affiché et hors écran est rejeté. Les mesures hors écran antérieures montrent des pics d’entrée et de reprise réduits, avec davantage de dépassements de 1/60 s sur 3 030 images par condition, de 30 à 40 sur Metal et de 42 à 52 sur WARP. Aucun gain global établi.

## Restent à vérifier

1. Sur le PC physique, contrôler localement la clé hôte ED25519 avant toute nouvelle connexion SSH. Aucune reconnexion pendant ce lot. Confirmer sur le poste le modèle du GPU puis tester le chemin matériel, la fenêtre visible, les bandeaux, la visée et le redimensionnement. Qualifier le jeu classique séparément.
2. Mesurer les présentations réelles sur Mac et Windows, tester la manette physique et écouter les effets. Vérifier sur chaque machine la reprise de Voyage après fermeture et une partie ordinaire d’Infini. Suivre [la fiche manuelle](ESSAI-MANUEL.md).
3. La distribution Mac Developer ID et la notarisation restent distinctes. Ces résultats de QA ne justifient aucune diffusion publique.

## Empreintes des deux kits conservés

- Ricochey-PC-DXGI.zip — `f5368b6d13d8e904a622bd5fa2e8183296174d71c002f180932fbc8866247c2d`
- Ricochey-Mac-Mesure.zip — `0062e1a276fef33e3d288dd1567027a98bdb87c1fe0e52653f024b3d01ed7d30`
