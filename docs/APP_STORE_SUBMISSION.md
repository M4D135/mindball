# Dossier de soumission App Store — Ricochey 1.0

État au 10 juillet 2026. Ce dossier prépare les champs et les contrôles locaux ; il ne remplace ni App Store Connect, ni une archive signée, ni un test physique.

## Blocages à confirmer avant publication

- **NOM LEGAL A CONFIRMER** : remplacer Ricochey / M4D135 par la personne ou l’entité juridique exacte dans le copyright, la politique et les obligations DSA.
- **BOITE SUPPORT A ACTIVER** : créer et tester `support@ricochey.estrasse.fr` avant d’utiliser l’URL publique.
- Déterminer le statut trader/non-trader DSA et fournir les coordonnées exigées pour l’UE.
- Confirmer les territoires. Ne pas ouvrir Chine continentale ou Vietnam sans les licences locales applicables aux jeux.
- Créer les deux achats non consommables et le leaderboard récurrent avant la revue.

## Identité et URLs

| Champ | Valeur préparée |
|---|---|
| Bundle ID | `com.m4d135.ricochey` |
| Version marketing | `1.0` |
| SKU recommandé | `RICOCHEY-IOS-1` — irréversible après création, à confirmer |
| Langue principale | Français |
| Catégorie | Games → Arcade ; secondaire Puzzle |
| Marketing | `https://ricochey.estrasse.fr/` |
| Support | `https://ricochey.estrasse.fr/support.html` |
| Confidentialité | `https://ricochey.estrasse.fr/privacy.html` |

Les textes FR/EN et les notes de revue sont structurés dans `source/godot/release/app_store_metadata.json`. Le test `test_release_readiness.gd` vérifie automatiquement les limites : nom et sous-titre 30 caractères, texte promotionnel 170 caractères, description 4 000 caractères, mots-clés 100 octets, noms IAP 30 caractères et descriptions IAP 45 caractères.

Référence Apple : [informations de l’app](https://developer.apple.com/help/app-store-connect/reference/app-information/app-information) et [informations de version](https://developer.apple.com/help/app-store-connect/reference/app-information/platform-version-information/).

## App Privacy — réponse candidate du build actuel

Réponse candidate : **Data Not Collected** par le développeur, sous réserve de l’audit final du binaire signé et des choix du compte Apple.

Justification actuelle :

- progression, réglages, métriques d’onboarding, niveaux personnels et files offline restent sur l’appareil ;
- les résumés de stage facultatifs sont désactivés par défaut, sans identifiant/date/score, plafonnés à 256, copiés ou effacés uniquement par une action du joueur ;
- l'ancien partage de niveaux par code serveur a été retiré du build boutique ; seul le copier/coller hors-ligne reste disponible ;
- aucun serveur développeur, SDK publicitaire, analytics tiers, IDFA, ATT ou domaine de tracking ;
- StoreKit et Game Center transmettent directement à Apple ; le code actuel ne récupère pas ces données sur un serveur Ricochey ;
- Apple précise que le développeur n’est pas responsable de déclarer les données collectées par Apple, mais doit déclarer celles qu’il récupère lui-même depuis des services Apple ;
- si AdMob, une télémétrie distante, un backend de partage, des crash reports tiers ou une collecte App Analytics sont activés, cette réponse doit être réouverte avant le build suivant.

Le manifeste généré déclare `NSPrivacyTracking = false`, aucune `NSPrivacyCollectedDataTypes`, et seulement les raisons d’API nécessaires à Godot : timestamp de fichiers (`DDA9.1`, `C617.1`), horloge système (`35F9.1`) et espace disque (`E174.1`, `85F4.1`). `build-native.sh ios` compare le manifeste source avec celui réellement embarqué.

Références : [App Privacy Details](https://developer.apple.com/app-store/app-privacy-details/) et [privacy manifests](https://developer.apple.com/documentation/bundleresources/privacy-manifest-files).

## Achats et Game Center

| Élément | Identifiant | Configuration |
|---|---|---|
| Jeu complet | `com.m4d135.ricochey.full_game` | Non-consumable |
| Atelier | `com.m4d135.ricochey.level_editor` | Non-consumable |
| Défi quotidien | `com.m4d135.ricochey.daily` | Leaderboard récurrent, quotidien, entier, ordre décroissant, frontière UTC |

Chaque IAP exige une localisation, un prix, une capture de revue et des notes. Apple limite le nom affiché à 30 caractères et la description à 45 caractères. Le leaderboard doit être associé à la version Game Center et testé avec des données sandbox.

## Captures à produire sur appareils signés

Apple exige 1 à 10 captures. Une série à la plus haute résolution peut être redimensionnée automatiquement pour les formats inférieurs.

| Cible | Portrait accepté | Paysage accepté | Série Ricochey recommandée |
|---|---:|---:|---|
| iPhone 6,9″ | `1320×2868` ou autre taille 6,9″ acceptée | `2868×1320` | titre, tunnel, boost, défi, atelier |
| iPad 13″ | `2064×2752` ou `2048×2732` | `2752×2064` ou `2732×2048` | titre, tunnel wide, carte, atelier, accessibilité |

Ne pas utiliser les screenshots Web comme preuves finales. Capturer la vraie app iOS/iPadOS, sans données de test trompeuses et avec une composition cohérente FR/EN. Référence : [spécifications des captures](https://developer.apple.com/help/app-store-connect/reference/app-information/screenshot-specifications).

La répétition locale est automatisée par `source/godot/capture-store-previews.sh` : dix compositions aux ratios logiques iPhone/iPad, mises aux dimensions Apple exactes et marquées visiblement `APERÇU LOCAL`. Elles servent uniquement à détecter les chevauchements et préparer le cadrage. Le passage aux fichiers physiques signés est décrit dans `STORE_CAPTURE_WORKFLOW.md` ; aucun PNG du dossier `build-store-previews/PREVIEW_ONLY/` n’est livrable.

## Matrice TestFlight minimale

La matrice opérationnelle versionnée se trouve dans `source/godot/qa/ios_device_matrix.tsv`. `source/godot/ios-device-qa.sh new-session` en crée une copie locale avec préflight, dossier de preuves et validation bloquante ; voir `IOS_DEVICE_QA.md`.

| Axe | Cas à valider | Preuve attendue |
|---|---|---|
| Installation | installation neuve, mise à jour, réinstallation | lancement sans crash, sauvegarde conforme |
| Appareils | iPhone A12/A13, iPhone récent, iPad | 60 fps cible, mémoire, chauffe 15 min |
| Orientation | portrait, wide, rotation, fenêtrage iPad | HUD et safe areas sans chevauchement |
| Contrôles | tactile 1 Doigt/Normal, clavier/souris iPad | aucune commande bloquée, aucun départ automatique |
| Audio | silencieux, volume, écouteurs, interruption | aucune musique forcée |
| Sauvegarde | force-quit en run, terminal, reprise | aucun double crédit XP/éclats |
| StoreKit | achat, annulation, pending, restore, refund/revocation | aucun droit prématuré ou persistant à tort |
| Game Center | compte absent, connexion, score, mode avion, retry, RANK, minuit UTC | local jamais bloqué, ack exact |
| Accessibilité | effets réduits, palette assistée, HUD 124 % | réglages persistants et lisibles |
| Données locales | défaut désactivé, activation, arrêt, export JSON, confirmation d’effacement | aucun fichier au boot, aucun envoi, FIFO 256, suppression main/tmp/backup |
| Réseau | Wi-Fi, cellulaire, offline, changement réseau | aucune perte locale |

Pour chaque anomalie : build, modèle, OS, orientation, mode, étapes, résultat attendu/réel, capture ou vidéo et fréquence.

## Notes de revue

Les notes anglaises prêtes à copier figurent dans le JSON. Aucun compte Ricochey n’est requis. Le reviewer doit utiliser un compte sandbox Apple pour les achats et Game Center, ouvrir `OPTIONS → RESTORE`, `INFINI` pour le paywall Jeu complet, `ATELIER +` pour l’Atelier et `DEFI DU JOUR → RANK` pour le leaderboard. `EPISODE 2` et `EPISODE 3` sont des emplacements `BIENTOT`, sans achat ni lancement possible. `OPTIONS → STYLE` contient uniquement des cosmétiques achetés avec les éclats locaux gagnés en jouant, sans monnaie vendue ni avantage ; `OPTIONS → DONNEES` démontre que les mesures locales sont désactivées par défaut et contrôlées par le joueur.

## Go / no-go

La soumission reste **NO-GO** tant qu’au moins un point manque : identité légale/DSA, boîte support fonctionnelle, produits et leaderboard App Store Connect, archive signée, audit privacy final, captures appareil, matrice TestFlight verte et notes de revue vérifiées.
