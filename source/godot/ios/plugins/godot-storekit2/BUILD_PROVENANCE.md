# Godot StoreKit 2 — build Ricochey

- Projet amont : `godot-sdk-integrations/godot-storekit2`.
- Commit plugin : `beabb0464072175b59281cab825c9d23761fc237` (27 avril 2026).
- API plugin : v0.2, classe dynamique `GodotStoreKit2`.
- Source Godot utilisée pour les headers : tag `4.7-stable`, commit `5b4e0cb0f62db61addd4782a024f306f3648c25e`.
- Outils : Xcode 26.6, SDK iPhoneOS 26.5, SCons 4.10.1.
- Architectures produites : iOS arm64, debug et release.
- Compatibilité 4.7 appliquée : ajout de `core/variant/type_info.h` au header du plugin afin de rendre `VARIANT_ENUM_CAST` explicite après la suppression de son include transitif.

## Empreintes des bibliothèques

```text
16c19ccaf42435daafca955d01733065f518b745b26eee509e626a2264c92f5a  godot-storekit2.debug.xcframework/ios-arm64/libgodot-storekit2.a
90c26ddd4965fe078ee45d79b1746c68b1fd186d4e0df553b43748108c9f508d  godot-storekit2.release.xcframework/ios-arm64/libgodot-storekit2.a
```

Le plugin est distribué sous licence MIT, reproduite dans `LICENSE`. Les binaires doivent être reconstruits et revalidés à chaque mise à niveau de Godot ou du plugin.
