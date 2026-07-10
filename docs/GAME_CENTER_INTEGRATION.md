# Intégration Game Center — Ricochey

## État validé

Le build iOS arm64 charge le plugin `GameCenter`, lie `GameKit.framework`, contient `register_gamecenter_types`, déclare `gamekit` dans `UIRequiredDeviceCapabilities` et active l’entitlement `com.apple.developer.game-center`. Le code local et la file hors ligne sont couverts par 35/35 tests ; la connexion réelle reste à valider sur un appareil signé après configuration App Store Connect.

Apple décrit cette étape comme l’initialisation du joueur Game Center, pas comme un système d’authentification utilisable par le jeu. Ricochey ne s’en sert donc jamais pour ouvrir une sauvegarde, un achat ou du contenu : [initialisation et configuration Game Center](https://developer.apple.com/documentation/gamekit/enabling-and-configuring-game-center).

## Contrat de score

- Leaderboard : `com.m4d135.ricochey.daily`.
- Type attendu dans App Store Connect : leaderboard récurrent quotidien, score entier, ordre décroissant.
- Un run quotidien utilise cinq niveaux déterministes, difficulté NORMAL et zéro continue.
- Un score n’est proposé que s’il est positif, daté du jour UTC courant, produit par le ruleset courant et supérieur au best local précédent.
- Le contexte transmis vaut `day_index × 1 000 000 + ruleset`.
- Le `submission_id` est le `run_id` local ; seul le callback portant exactement cet identifiant retire l’entrée.

Le plugin a été migré de l’ancien `GKScore` vers l’API moderne `GKLeaderboard.submitScore`, qui accepte un score et un contexte : [API Apple de soumission](https://developer.apple.com/documentation/gamekit/gkleaderboard/submitscore(_:context:player:leaderboardids:completionhandler:)). Apple fournit les occurrences récurrentes pour les compétitions planifiées : [leaderboards récurrents](https://developer.apple.com/documentation/gamekit/creating-recurring-leaderboards).

## Mode hors ligne

`platform/game_center.gd` conserve la file dans `user://ricochey_game_center_queue.json` avec écriture temporaire, remplacement atomique et backup. La file :

- garde au plus 64 éléments ;
- remplace un score en attente par un meilleur score du même contexte ;
- conserve l’élément après erreur réseau ou refus natif ;
- applique un retry exponentiel borné entre 5 secondes et 6 heures ;
- ignore tout callback absent, tardif ou portant un autre identifiant ;
- purge les entrées d’un jour ou d’un ruleset obsolète.

Cette dernière règle évite d’envoyer le score d’hier dans l’occurrence d’aujourd’hui. Le score reste toutefois dans l’historique local du défi. Game Center est une réplication best-effort : ses erreurs n’annulent jamais le best local, la série, le profil, l’XP, les éclats ou la reprise de run.

Sur Web et desktop, aucun score n’est mis en file. Le bouton `RANK` affiche « CLASSEMENT GAME CENTER SUR IOS ». Sur iOS, il ouvre le dashboard du leaderboard après initialisation du joueur.

## Plugin natif reproductible

Les binaires sous `source/godot/ios/plugins/gamecenter/` proviennent de `godot-sdk-integrations/godot-ios-plugins` au commit `caafb2c7fbfb5c72a64f163c76449274fa49abaa`, compilé contre Godot 4.7 stable `5b4e0cb0fd279832bbdd69fed5354d4e5ad26f88`. `BUILD_PROVENANCE.md`, le patch iOS 16/API moderne, la licence MIT et les SHA-256 sont versionnés avec les XCFrameworks.

Le preset et `build-native.sh ios` échouent si le plugin, l’entitlement, GameKit ou le symbole d’initialisation disparaissent. Référence de structure : [plugins iOS Godot](https://docs.godotengine.org/en/stable/tutorials/platform/ios/ios_plugin.html) et [dépôt des plugins iOS](https://github.com/godot-sdk-integrations/godot-ios-plugins).

## Configuration Apple restante

1. Activer Game Center pour l’App ID `com.m4d135.ricochey` dans Certificates, Identifiers & Profiles.
2. Créer ou régénérer le profil de distribution contenant l’entitlement Game Center.
3. Créer le leaderboard récurrent `com.m4d135.ricochey.daily` dans App Store Connect et l’associer à l’app/version.
4. Aligner son début et sa récurrence quotidienne sur la frontière UTC utilisée par Ricochey.
5. Tester sur iPhone et iPad signés : compte connecté, compte absent, refus, mode avion, reconnexion, force-quit avec score en attente, retry, dashboard `RANK` et passage de minuit UTC.
6. Contrôler dans l’archive signée que `com.apple.developer.game-center = true` est bien présent dans les entitlements effectifs.
7. Revoir le questionnaire App Privacy et la politique de confidentialité avant soumission, sans supposer que l’usage d’un service Apple dispense de déclaration.

Apple exige l’entitlement Game Center pour les nouvelles soumissions qui activent cette capacité : [mise à jour des capacités et entitlements](https://developer.apple.com/help/account/reference/capability-entitlement-updates/) et [entitlement Game Center](https://developer.apple.com/documentation/bundleresources/entitlements/com.apple.developer.game-center).
