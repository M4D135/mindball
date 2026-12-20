# Voyage C1 · Essai privé Windows

Base du client Windows `8ca020d46eba` (0.1.9 build 54). Le numéro est aussi celui de la préversion publique. Vérifier le commit du paquet et le titre Voyage C1 avant tout essai. Le profil temporaire de C1 est conservé.

## Construction

Les options suivantes restent désactivées par défaut. Elles nécessitent le candidat Voyage. Utiliser des répertoires de construction séparés pour les comparer avec les ressources d’origine.

- `RICOCHEY_SURFACES_PREPAREES=ON` réduit les 40 textures avant la fabrication du paquet. Le décodeur WIC du jeu produit les pixels de référence. L’outil relit chaque PNG 512 × 512 et rejette toute différence RGBA. Le reçu est enregistré dans `surfaces-preparees.log`. L’outil reste dans le répertoire de construction. La taille du cache en jeu est inchangée et le menu ne charge aucune scène supplémentaire.
- `RICOCHEY_FILE_COURTE=ON` demande et vérifie une limite d’une image sur le périphérique D3D11 WARP qui présente vers une fenêtre uniquement quand le lancement demande explicitement `--warp`. Le repli automatique sur WARP, les périphériques matériels et les rendus sur texture gardent le réglage initial. La limite réduit les pics en vol sur les agents de test, mais augmente le temps de présentation lors du changement de format. Une erreur de configuration WARP arrête l’essai.

Depuis la racine, avec MSVC x64, CMake et Python sous Windows, ces commandes construisent et contrôlent la combinaison.

```powershell
cmake -S source/ferro/windows -B build-c1-fluidite -A x64 -DRICOCHEY_VIRAGES_LOCAL=ON -DRICOCHEY_VOYAGE_VIRAGE=ON -DRICOCHEY_CANDIDAT_VOYAGE=ON -DRICOCHEY_SURFACES_PREPAREES=ON -DRICOCHEY_FILE_COURTE=ON
cmake --build build-c1-fluidite --config Release --target Ricochey --parallel 3
ctest --test-dir build-c1-fluidite -C Release --output-on-failure --no-tests=error -R '^(accueil_cockpit_windows|reprise_voyage_windows|hud_cockpit_windows|demonstration_trois_minutes|manette_xinput_fenetre|candidat_reprise_en_cours)$'
```

## Vérification

La recette CI `ricochey-fluidite-c1.yml` compare les captures d’un client sans options et du candidat, puis vérifie le client extrait du ZIP. Le lancement normal garde la sélection du pilote de C1. Les essais graphiques en rendu logiciel se lancent avec `--warp`. Les contrôles du cockpit, de la démo et de la manette capturent le rendu dans une fenêtre cachée.

La comparaison temporelle se fait dans la branche `codex/candidat-c1-comparaison-dxgi`. Elle contrôle le même parcours de 6 000 pas avec deux sas, une défaite et la reprise par R. Puis elle vérifie une pause avec redimensionnement, la reprise du vol et T. Ces mesures sur WARP ne qualifient ni l’Intel du PC, ni la cadence d’affichage physique, ni la disparition du gel signalé. Ce paquet n’est destiné à aucune publication.
