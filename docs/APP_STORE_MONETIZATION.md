# Ricochey App Store / macOS monetization plan

Last audit: 2026-07-10.

Native status: the official StoreKit 2 plugin is compiled against Godot 4.7, enabled in the iOS preset, connected through an asynchronous adapter, and linked into the arm64 Release binary. Production ownership still requires App Store Connect products and a verified Apple sandbox/TestFlight transaction on physical hardware.

## Product model

Use Apple in-app purchases for all digital unlocks.

- `com.m4d135.ricochey.full_game`: non-consumable. Unlocks the 50 official levels, the 50 IA levels, infinite mode, and removes ads.
- `com.m4d135.ricochey.level_editor`: non-consumable. Unlocks the level editor, personal packs, testing, export/import/share flows.

Free build behavior:

- Official and IA campaigns run as a 5-level demo.
- Infinite mode opens the full-game paywall.
- Personal levels/editor opens the editor paywall.
- Restore purchases is available from Options and from each paywall.

## Ads policy

Ads are allowed only for players without the full-game purchase.

- Interstitials: only after game over or menu transitions, never mid-run.
- Rewarded ads can be added later for an optional continue, but no forced rewarded ad should gate normal progress.
- No ads in the editor flow.
- Full-game purchase disables ads.

The current Godot build contains the facade only. It does not show ads until a native AdMob plugin is installed and configured.

## iOS App Store checklist

- App Store Connect app bundle id: `com.m4d135.ricochey`.
- Create both non-consumable IAP products above before TestFlight review.
- Add a visible Restore Purchases path; the game already has `RESTORE ACHATS` in Options and `RESTORE` in paywalls.
- Export an App Store/TestFlight build, not the development IPA.
- Increment marketing version/build for each upload.
- Remove unused camera/microphone/photos permission strings unless a real feature uses them.
- Keep the privacy manifest current.
- With AdMob: add SKAdNetwork IDs, Google Mobile Ads privacy manifest, ATT text if IDFA/tracking is requested, and App Privacy answers for ad data collection.
- Add a privacy policy URL and support URL in App Store Connect.
- Add review notes with product IDs and any sandbox test expectations.

## macOS checklist

- Decide Mac App Store vs direct notarized distribution.
- Mac App Store: use the same non-consumable IAP products when possible, enable sandbox/signing, and include restore.
- Direct distribution: notarize, harden runtime, and do not use external payment for iOS-only content parity claims.
- Keep full-screen/wide defaults, but test windowed mode for review screenshots and accessibility.

## Native commerce work still required

- Create/configure both App Store Connect products and validate purchase, pending approval, cancellation, restore and refund on physical iOS devices.
- Install/configure AdMob or a native ad bridge exposing `show_interstitial`.
- Keep the Web simulator restricted to localhost; never grant production purchases from local buttons without a verified StoreKit transaction.

## References

- Apple App Review Guidelines: https://developer.apple.com/app-store/review/guidelines/
- Apple In-App Purchase: https://developer.apple.com/in-app-purchase/
- Apple App Privacy Details: https://developer.apple.com/app-store/app-privacy-details/
- Apple privacy manifests: https://developer.apple.com/documentation/bundleresources/privacy-manifest-files
- Apple App Review process: https://developer.apple.com/distribute/app-review/
- Godot iOS plugins: https://docs.godotengine.org/en/stable/tutorials/platform/ios/ios_plugin.html
- Godot StoreKit 2 plugin: https://github.com/godot-sdk-integrations/godot-storekit2
- Godot iOS plugins repository: https://github.com/godot-sdk-integrations/godot-ios-plugins
- Google AdMob iOS privacy strategies: https://developers.google.com/admob/ios/privacy/strategies
- Google AdMob iOS quick start: https://developers.google.com/admob/ios/quick-start
