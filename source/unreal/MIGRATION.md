# Migration Godot vers Unreal Engine 5.8

## Décision produit

Ricochey devient un jeu natif Unreal pour macOS, Windows et iOS. La version jouable Web est abandonnée. Le site public devient uniquement une vitrine avec téléchargements desktop et lien App Store.

## Règle de portage

Le dossier `source/godot/` est gelé comme référence jusqu'à parité mesurée. On ne traduit pas les scènes ligne par ligne : on porte les contrats de gameplay, les seeds, les packs retouchés, l'économie, l'admin et les tests dans des modules C++ Unreal. Chaque système est retiré de l'oracle Godot seulement après comparaison et validation native.

## Tranches

1. **Socle natif** — cible C++, pas fixe, tunnel, menu, commandes et tests déterministes.
2. **Cœur complet** — collisions, obstacles franchissables, effet de raquette, vies, score, reprise et génération procédurale.
3. **Contenu** — import de l'Épisode 1 (50 stages retouchés), éditeur Admin local, validation géométrique anti-passage impossible.
4. **Métajeu** — tutoriel, carte, défi quotidien, cosmétiques, accessibilité et sauvegarde.
5. **Plateformes** — Game Center/StoreKit via Online Services et StoreKit natif, haptique iOS, signatures et builds Mac/Windows.
6. **Publication** — QA appareil, performance, captures, notarisation/signatures et pages de téléchargement.

## Garde-fous

- aucune avance automatique en mode tactile Normal ;
- `Q` avancer, `S` boost, `D` wide/portrait sur ordinateur ;
- aucun obstacle ne peut créer un triangle trop étroit ou un passage collé au sol/plafond ;
- les Épisodes 2 et 3 restent indisponibles avant leur passe manuelle ;
- le mode Admin est exclu des builds Shipping publics ;
- Windows est construit et testé sur Windows, pas cross-compilé depuis macOS ;
- une build iOS n'est dite validée qu'après signature, installation et essai sur appareil.
