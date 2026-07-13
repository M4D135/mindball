# Captures boutique Ricochey

Ce workflow sépare strictement les répétitions locales des captures finales App Store. Une répétition sert à contrôler la composition et le responsive ; seule une capture de la vraie app iOS/iPadOS signée sur appareil physique peut entrer dans App Store Connect.

## Générer les répétitions locales

Depuis `source/godot/` :

```bash
./capture-store-previews.sh
```

Le script :

- lance les 46 tests avant la génération, sauf avec `--skip-tests` ;
- rend avec le renderer Mobile sur Metal aux dimensions logiques des appareils ;
- produit cinq compositions iPhone 6,9″ et cinq compositions iPad 13″ ;
- agrandit les répétitions aux dimensions Apple exactes et vérifie dimensions, format PNG et absence d’alpha ;
- isole le profil, le checkpoint, l’éditeur, StoreKit et Game Center ;
- ajoute le bandeau `APERÇU LOCAL · REMPLACER PAR UNE CAPTURE iOS`.

Les sorties se trouvent dans `source/godot/build-store-previews/PREVIEW_ONLY/`. Ce dossier est ignoré par Git et contient aussi un avertissement `README.txt`. **Ne jamais envoyer ces PNG à App Store Connect.**

Pour ne répéter qu’une composition :

```bash
./capture-store-previews.sh --skip-tests --only iphone-03-boost
```

Le plan source est `source/godot/assets/appstore/store_capture_plan.tsv` : titre, tunnel, boost, défi quotidien et atelier sur iPhone ; titre, tunnel wide, carte, atelier et accessibilité sur iPad.

La répétition locale fige volontairement le défi au `11.07 UTC` pour rester comparable d’un run à l’autre. Sur l’appareil signé, l’écran affiche la vraie date UTC du lancement.

## Capturer sur iPhone et iPad signés

Méthode préférée : installer la même révision via Xcode/TestFlight, naviguer réellement jusqu’à chaque écran, puis utiliser la capture système de l’appareil. Le score et les données visibles doivent provenir de cette session réelle.

Pour reproduire exactement une composition dans une build **Debug signée**, ajouter temporairement dans le Scheme Xcode :

```text
--store-capture
--store-shot=title
--touch-ui
--quality-strong
--no-attract
--portrait
```

Remplacer `title` par `tunnel`, `boost`, `daily`, `map`, `editor` ou `accessibility`, et utiliser `--wide` pour une composition paysage. Ce mode est refusé par une build Release, n’initialise ni StoreKit ni Game Center et ne sauvegarde pas la progression. Il ne faut ajouter **ni** `--capture-rehearsal` **ni** `--shot` sur l’appareil : le premier afficherait le bandeau PREVIEW, le second écrirait un PNG local au lieu d’utiliser la capture système iOS.

Pour les écrans d’achat ou de classement, ne pas employer le mode capture : utiliser les vrais services sandbox sur la build signée.

## Contrôle avant livraison

Pour chaque fichier final :

- iPhone portrait `1320×2868` ou paysage `2868×1320` ;
- iPad portrait `2064×2752` ou paysage `2752×2064` ;
- PNG opaque, sans bandeau PREVIEW, sans panneau admin et sans mention sandbox ;
- même langue, même révision et même réglage visuel sur toute la série ;
- modèle, version iOS/iPadOS, orientation, build et scène consignés dans la fiche de playtest ;
- aucune mise à l’échelle des captures finales : les dimensions doivent venir directement de l’appareil.

Contrôle rapide d’un PNG sur macOS :

```bash
sips -g pixelWidth -g pixelHeight -g hasAlpha capture.png
```

La série finale reste bloquée tant que les deux appareils physiques, l’archive signée et la matrice TestFlight ne sont pas validés.

Référence vérifiée le 11 juillet 2026 : [spécifications officielles des captures App Store](https://developer.apple.com/help/app-store-connect/reference/app-information/screenshot-specifications?page_id=111069).
