# Trip · 0.3.0 alpha 1

Casse-briques en vue subjective. Onze décors, huit gardiens. Cristaux donne accès aux sept salles de Semis.

## Jouer

Vise à la souris, aux flèches ou au stick gauche. Un clic, Espace ou le bouton sud sert la boule. Maintiens pour avancer plus vite. En visant avec le bord de la vitre, tu changes l’angle du renvoi.

Échap ou Start met le jeu en pause. B ou le bouton ouest permet de changer de mode à l’accueil ou en pause et repart du début. R recommence, M coupe le son et F11 passe en plein écran. Q quitte depuis la pause ou l’accueil.

Le jeu comporte des éclairs et des mouvements rapides. C active ou désactive le mode Confort. Il atténue les effets et désactive la pulsation du cadre. Il est actif au premier lancement. Le record de Trip et les réglages sont conservés dans le profil local TripRust.

## Compiler

Rust stable avec l’édition 2024 sur macOS Apple Silicon ou Windows x64. Le code du jeu, le dessin logiciel, les instruments, les commandes et la fenêtre sont en Rust. Les bibliothèques Rust utilisent les services graphiques, audio et d’entrée du système. Aucun exécutable de la version précédente n’est requis.

```sh
cargo build --release --locked
cargo test --release --locked
cargo test --manifest-path semis/Cargo.toml --release --locked
cargo run --release --locked -- --controle images
cargo run --release --locked -- --pilote
```

Le contrôle hors écran enregistre onze couloirs en 960 × 540 et joue cent parties. Le pilote de bureau ouvre la fenêtre et présente 120 images avant de quitter. La comparaison entre Mac et Windows porte sur les captures du moteur Rust.

Cette version expérimentale adapte les mécaniques de la 0.2.2. Les décors, les instruments et le rythme des étapes ont changé. Les huit anciennes salles d’arcade, les cinématiques, la collection et les sauvegardes de la version Metal ne sont pas repris.
