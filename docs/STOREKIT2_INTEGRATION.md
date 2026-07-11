# Intégration StoreKit 2 — Ricochey

## État

Le plugin officiel `godot-sdk-integrations/godot-storekit2` est compilé pour le moteur exact du projet, Godot 4.7 stable, puis activé dans le preset iOS. Le build Xcode Release arm64 lie réellement `StoreKit.framework`, le runtime Swift et le symbole d’initialisation du plugin.

Cette intégration est techniquement complète mais pas encore certifiée commercialement : les produits App Store Connect et les transactions sandbox sur appareil physique restent à créer et à tester.

## Flux

```text
Paywall/HUD
    ↓
RicocheyCommerce
    ↓
RicocheyStoreBridge
    ↓ ClassDB.instantiate("GodotStoreKit2")
Plugin Swift StoreKit 2
    ↓
App Store
```

- `platform/commerce.gd` contient les règles de droits, la démo cinq stages et le cache offline.
- `platform/store_bridge.gd` est le seul code qui connaît l’API dynamique iOS.
- `ios/plugins/godot-storekit2/` contient les bibliothèques debug/release arm64, leur licence et leur provenance.
- `build-native.sh ios` échoue si StoreKit ou le symbole d’initialisation n’est plus lié au binaire final.

## Invariants de sécurité

- Aucun `unlock all` n’est compilé dans le runtime.
- `--store-sandbox` est ignoré par les exports Release natifs ; il reste réservé aux exécutions debug.
- Une requête d’achat ne donne aucun droit ; seul un état natif `PURCHASED` ou `RESTORED` le fait.
- `PENDING` et `DEFERRED` conservent le paywall sans débloquer le contenu.
- `CANCELED` et `FAILED` n’accordent rien.
- `REFUNDED` ou `EXPIRED` révoquent le produit et réactivent la politique gratuite.
- Les identifiants inconnus sont refusés, y compris via le callback natif de compatibilité.
- La restauration appelle `AppStore.sync()` uniquement après une action explicite du joueur.
- Le fichier local est un cache offline avec backup, jamais la source d’une nouvelle transaction native.

## Produits

- `com.m4d135.ricochey.full_game` : Épisode 1 (pack fixe de 50 stages retravaillés), futurs épisodes publiés et mode Infini procédural.
- `com.m4d135.ricochey.level_editor` : Atelier, packs personnels et partage.

Ce sont deux achats non consommables indépendants. Acheter le jeu complet ne débloque pas automatiquement l’Atelier.

## Sandbox Web local

Le Web ne simule jamais un achat sur le domaine public. Pour tester le parcours sans débit :

```text
http://127.0.0.1:8781/?store-sandbox=1&store-reset=1
```

Le sandbox exige `localhost`, `127.0.0.1` ou `::1`. Après cette validation, le runtime transmet un marqueur interne que les exports desktop refusent. `store-reset=1` efface seulement le cache de droits sandbox. Le paywall affiche « SANDBOX LOCAL — AUCUN DÉBIT » et le bouton « SIMULER ACHAT ».

En dehors de ce contexte, le Web affiche la démo et « ACHATS DISPONIBLES DANS L’APP iOS » sans pouvoir accorder un droit.

## Validation iOS restante

1. Créer l’app et les deux produits non consommables dans App Store Connect.
2. Accepter les contrats Paid Apps et renseigner fiscalité/banque si nécessaire.
3. Attendre que les produits soient disponibles dans le sandbox Apple.
4. Construire avec `./build-native.sh ios`, signer le projet dans Xcode et installer sur un iPhone physique.
5. Tester achat réussi, annulation, Ask to Buy/en attente, restauration après réinstallation et achat sur un deuxième appareil.
6. Simuler/remonter un remboursement et confirmer la révocation au prochain lancement.
7. Tester sans réseau : un droit déjà vérifié doit rester utilisable depuis le cache ; aucun nouvel achat ne doit être inventé.
8. Répéter sous TestFlight avant soumission.

## Version du plugin

Le plugin amont v0.2 est annoncé comme encore évolutif. Aucune archive 4.7 n’étant publiée, les binaires ont été reconstruits depuis le commit `beabb046` avec les headers Godot `4.7-stable` (`5b4e0cb0`). La seule adaptation source ajoute l’include explicite de `core/variant/type_info.h` requis par Godot 4.7.

Références : [plugin StoreKit 2 officiel](https://github.com/godot-sdk-integrations/godot-storekit2), [plugins iOS Godot](https://docs.godotengine.org/en/stable/tutorials/platform/ios/ios_plugin.html), [achats intégrés Apple](https://developer.apple.com/in-app-purchase/).
