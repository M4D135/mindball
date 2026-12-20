# Ricochey · essais du 20 décembre 2026 à partir de 08 h 09 CET

Candidat Mac [7bad12f](https://github.com/M4D135/ricochey-pack/commit/7bad12fb306b27f1ea10a7aa563a6e5acd0ef282), branche codex/virages-mac-affichage. Le nouveau kit Ricochey-Mac-Ecran.zip est réservé au test local. Son empreinte SHA-256 est `b155fde99d60de384b6726f9e7c89606b884338cc7ba9a19339b4040d829ff41`. L’exécutable extrait a été comparé à celui lancé, puis sa signature ad hoc vérifiée.

## Présentation Metal observée

Mac M5 sur batterie, mode économie désactivé. Écran interne Retina 2 880 × 1 864, mode 60 Hz rapporté par CoreGraphics. Surface Metal de 1 280 × 828 pixels. La fenêtre de mesure reste accessoire, sans activation ni réception des clics. L’essai utilise les commandes du témoin et deux pas de simulation par image sauf lors du raté et de l’arrivée.

La recette initiale a échoué avant la première image. Une fois la visibilité AppKit obtenue, un second essai a donné deux horodatages nuls sur le pont. Ces deux lancements sont rejetés. Le correctif attend une présentation neutre confirmée avant de soumettre les images du menu. Les amorces sont journalisées à part. Les 1 013 notifications de chaque parcours doivent toutes être positives et strictement ordonnées.

| Dossier | Condition | Intervalles mesurés | Entrée | Reprise | p95 | Maximum | Au-delà de 1/60 s | Au-delà de 25 ms |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| ecran-0814 | A1 sans cache | 1 010 | 33,33 ms | 16,67 ms | 16,67 ms | 33,33 ms | 578 | 1 |
| ecran-0816 | A1 sans cache | 1 010 | 33,33 ms | 16,67 ms | 16,67 ms | 33,33 ms | 588 | 1 |

Chacune des deux passes complètes a conservé les 2 018 pas, le raté au pas 521, la reprise, l’ascenseur, l’arrivée et le retour au titre. Aucun drawable indisponible ni file pleine. Le décompte strict à 1/60 s inclut la gigue de l’horodatage autour du seuil. La durée du traitement jusqu’à l’affichage est une mesure distincte de l’intervalle entre deux présentations.

Dans les deux cas, le retour d’activité a interrompu B1 avec cache. Les deux séries partielles sont exclues de la comparaison. Elles ne suffisent pas à chiffrer le bénéfice du cache. Les précédents résultats hors écran restent inchangés, avec 30 puis 40 dépassements sur Metal et 42 puis 52 sur WARP pour 3 030 images par condition.

## Contrôles indépendants et limites

- Le témoin hors écran reproduit les huit captures, les 2 018 pas et les 27 événements audio précédents. Silence vérifié en mode muet avec Confort, en pause et au titre. Aucun test d’écoute humaine, de manette physique ou de partie humaine complète.
- L’exécutable standard recompilé reste identique octet pour octet au standard précédent. Les empreintes du profil et de l’app installée sont inchangées. Aucun remplacement de l’installation ou des paquets publics.
- Aucune connexion au PC Windows. L’identité de la clé hôte à 192.168.1.99 reste à confirmer localement. Les contrôles Windows sur matériel réel et la distribution Mac Developer ID et notarisation restent ouverts.
