# Ricochey · virages locaux · 20 décembre 2026

Candidat de développement isolé. La version publique 0.1.9 build 54 et ses téléchargements restent en place.

## Jouer

Sur Mac, ouvrir **Ricochey Virages.app**. Sur Windows, extraire entièrement Ricochey-Virages-Windows.zip et ouvrir Ricochey.exe à côté du dossier Ressources. Au titre, taper **V**. Sous Windows, **Jouer → Virages · parcours local** ouvre aussi le parcours.

Viser à la souris, appuyer sur Entrée pour servir, maintenir Entrée pour attraper et Espace pour avancer. Échap met en pause ou reprend. Après un raté, R relance du départ sûr. T ramène au titre, y compris à l’arrivée. Si le calcul de contact reste incertain, revenir avec T.

Le joueur dirige le parcours sans pilote. Aucune sauvegarde du parcours. Le candidat Mac n'ouvre aucun profil. Le candidat Windows réserve aux modes classiques un dépôt distinct dans le dossier temporaire Ricochey-Virages-Local et laisse le réglage de croisière du joueur intact.

## Résultats

- Sources du candidat Mac b7be1c3, issu de 83593cc et b7a946b. Windows 4c06b8f, issu de 93c4a4ca sur c2c764b. Les deux emploient le même Parcours avec ascenseur et la même Session. Le témoin piloté est réservé au test.
- Fenêtres de jeu hors écran ou cachées, événements injectés. Titre, entrée, service, raté unique au pas 521, reprise explicite, arrivée en 1 497 pas, retour au titre. Virages gauche et montée, bille en XYZ monde, ascenseur avec contact de plaque et de coque, quatre services, trois prises, dix-huit contacts fixes, quatre raccords. Huit captures en vol par système. Aucun profil de joueur utilisé.
- Comparaison des 2 018 pas par tests/ComparerRaccord.py. Commandes, prises et contacts identiques. Premier écart au pas 224 sur Y de l'ascenseur. Maximum 0,000003815 cm sur l'ascenseur et 1,43 × 10⁻¹⁴ cm sur la bille, sous les seuils. Le journal provient du témoin contrôlé contre le jeu à chaque pas.
- Sans option locale, suite CPU Mac avec Voyage et Infini, contrôle du contenu de l'application contre la base publiée reconstruite. Windows standard, six tests réussis dont reprise Voyage et rendu Voyage/Infini. Absence du commutateur local vérifiée dans le binaire standard Windows.
- [CI Windows, preuves et exécutable](https://github.com/M4D135/ricochey-pack/actions/runs/50556966674). Les archives ont aussi été conservées sur le Mac avec leurs empreintes SHA-256.

## Reproduire depuis source/ferro sur chaque branche

Mac avec Metal, dans un dossier de sortie neuf et inscriptible.

```sh
out=$(mktemp -d)
RICOCHEY_VIRAGES_LOCAL=1 bash construire.sh "$out/local"
mkdir "$out/images"
RICOCHEY_QA_HORS_ECRAN=oui RICOCHEY_QA_MENU_VIRAGES=1 RICOCHEY_CAPTURES="$out/images" "$out/local/Ricochey.app/Contents/MacOS/Ricochey" --essai > "$out/menu.log" 2>&1
```

Windows x64 avec MSVC, depuis PowerShell.

```powershell
cmake -S windows -B local -A x64 -DRICOCHEY_VIRAGES_LOCAL=ON
cmake --build local --config Release --target Ricochey --parallel 3
New-Item -ItemType Directory -Path preuves
Start-Process ./local/Release/Ricochey.exe -ArgumentList '--essai-virages --journal preuves/menu.log' -Wait -PassThru
```

## Limites à lever

Parcours autonome au titre. Aucun ajout à Voyage, Infini, bonus ou progression. Windows emploie Direct3D 11 WARP et des matériaux de diagnostic. La preuve automatisée ne mesure ni l'ergonomie, ni la cadence réelle, ni les périphériques physiques. Le PC physique reste à valider par une connexion SSH vérifiée. Restent également le contrôle humain sur les deux machines, la reprise du profil ordinaire sur matériel, la manette, le son et la distribution Mac Developer ID et notarisée. Aucun déploiement autorisé par cette seule recette.
