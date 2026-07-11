# Ricochey App Store / macOS monetization plan

Last audit: 2026-07-11.

Native status: the official StoreKit 2 plugin is compiled against Godot 4.7, enabled in the iOS preset, connected through an asynchronous adapter, and linked into the arm64 Release binary. Production ownership still requires App Store Connect products and a verified Apple sandbox/TestFlight transaction on physical hardware.

## Product model

Use Apple in-app purchases for all digital unlocks.

- `com.m4d135.ricochey.full_game`: non-consumable. Unlocks Episode 1 (a fixed pack of 50 generated, then hand-tuned stages), procedural Endless mode, and future published episode packs.
- `com.m4d135.ricochey.level_editor`: non-consumable. Unlocks the level editor, personal packs, testing, export/import/share flows.

Cosmetics are deliberately outside StoreKit. Five ball styles and five paddle styles are bought in `OPTIONS → STYLE` only with local shards earned through play. The score contribution to shards and XP is capped per completed stage, so repeatedly farming one passage cannot inflate the local economy. Ricochey does not sell shard packs, random rewards, paid lives, boosts, or gameplay advantages; equipped styles change surface tint, trail, paddle color, and paddle sound only.

Free build behavior:

- Episode 1 runs as a 5-stage demo out of its fixed 50-stage pack.
- Episode 2 and Episode 3 are visible as `BIENTOT` placeholders but cannot launch or trigger a purchase until their hand-tuned packs are ready.
- Infinite mode opens the full-game paywall.
- Personal levels/editor opens the editor paywall.
- Restore purchases is available from Options and from each paywall.
- The same local cosmetic panel is available in the demo, so a free player can spend earned shards without creating an Apple transaction or account.
- Completing stage 5 first leaves `ULTIMATE LIGHT` and the earned shards/XP visible. A separate player action opens the full-game offer; only a second action on the localized purchase button can start StoreKit. Closing that offer returns to the title, while Restore remains available.

## Ads policy

No advertising SDK ships in the current build. Ricochey launches as a free demo with permanent premium unlocks, without interstitial, rewarded-ad continue, energy timer, paid lives, paid currency, or loot boxes. Any future ad or currency experiment would require a separate product, economy, and privacy review before implementation.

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
