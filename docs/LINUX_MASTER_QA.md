# Ricochey Linux Master — protocole de qualification

Ce document définit la seule voie de promotion de Ricochey. Linux sur
`david-pc` est la version maître. Aucun port iOS, macOS ou Windows ne commence
avant que toutes les preuves ci-dessous soient vertes sur le même commit.

## Rôles des machines

- `david-pc` : unique source canonique, build UE 5.8 et qualification RTX 5090.
- Forgejo sur le VPS : code, branches, tags et historique. Aucun artefact lourd.
- Spark : paquets, symboles, captures, mesures, journaux et manifestes validés.
- Mac : dialogue et orchestration uniquement. Aucun studio de développement.

## Verrou david-pc

La restitution humaine explicite de la fenêtre Unreal est obligatoire. Un
fichier libre ou une absence de processus ne constitue jamais un feu vert.

Après restitution explicite seulement :

```bash
KBZA_UNREAL_MANUAL_CLEARANCE=Ricochey \
  source/unreal/Scripts/package_linux.sh
```

Les harnais acquièrent en plus, sans attente implicite, le flock commun
`/tmp/kbza-unreal-exclusive.lock`. Une contention termine avant tout lancement
UE/UBT/UAT. À la fin, Ricochey rend explicitement le verrou et confirme zéro
processus Unreal ou Ricochey.

## Conditions préalables

- arbre Git propre et commit poussé ;
- GPU RTX 5090, pilote, noyau, version UE et paramètres enregistrés ;
- aucune charge concurrente de projet ;
- textures PBR sources générées en 4096 × 4096 minimum ;
- profil Ultra résolu et relu : TSR, Lumen GI, Lumen reflections avec HWRT et
  hit lighting, ombres RT/VSM, screen percentage et qualité Cinematic ;
- aucun `RICOCHEY_SKIP_*` dans une construction maître.

## Matrice obligatoire

### Build et tests

1. Build Editor Linux UE 5.8.
2. Suite Automation `Ricochey`, zéro échec.
3. BuildCookRun Linux Shipping frais, dans un dossier vide et identifié par
   commit.
4. Audit du binaire Shipping et manifeste SHA-256 exhaustif.

### Captures 4K

Capturer les stages 1, 5, 37, 39 et 50 :

- paysage réel 3840 × 2160 ;
- portrait réel 2160 × 3840 ;
- titre/menu, gameplay, vitesse, impact, verre et raquette visibles ;
- aucune image réutilisée, écrasée ou issue d’une résolution différente.

La revue humaine vérifie notamment : géométrie épaisse sans fuite, profondeur
du verre correcte, raquette PBR éclairée, reflets de bille cohérents, matériaux
4K, ombres, brouillard volumétrique, bloom/lens flare retenus, lisibilité du HUD
et absence de frame noire.

### Performance Development

- trois répétitions statiques 4K par stage 1, 5, 37, 39 et 50 ;
- un parcours dynamique long ;
- résultat moteur JSON/CSV frais pour chaque run ;
- résolution réellement rendue égale à la résolution demandée ;
- timing GPU valide et zéro frame rejetée.

Seuils maître par défaut :

- moyenne >= 60 FPS ;
- 1 % low >= 55 FPS ;
- p99 <= 18,2 ms ;
- dérive absolue <= 5 % ;
- hitches < 0,1 % des frames ;
- VRAM carte <= 28 672 MiB ;
- dérive entre répétitions <= 5 %.

Une moyenne 4K proche de 30 FPS, même visuellement belle, n’est pas une preuve
de version maître 60 FPS.

### Smoke black-box Shipping

Le paquet réellement archivé est lancé comme un joueur, sans éditeur :

- fenêtre réelle sur le display de QA ;
- navigation et entrée injectées de l’extérieur ;
- capture externe du framebuffer ;
- PID, code de sortie, CPU, RSS, GPU, VRAM et durée enregistrés ;
- aucun fatal, assert, matériau de secours, écran noir ou outil Development ;
- arrêt propre et zéro processus résiduel.

Un simple timeout offscreen sans fatal ne vaut pas validation Shipping.

## Promotion et archivage

La promotion n’est permise que si build, tests, captures, performances, smoke
Shipping et revue humaine portent le même SHA Git et sont tous verts.

1. Pousser le commit dans un dépôt Forgejo privé et protéger `main`.
2. Créer ensuite seulement un tag annoté `linux-vX.Y.Z`.
3. Assembler sur `david-pc` :

   ```text
   package/  symbols/  qa/4k/  benchmarks/  logs/  manifests/
   ```

4. Transférer vers :

   ```text
   /home/m4d135/dav/artifacts/ricochey-linux/.incoming/<version>-<sha>/
   ```

5. Vérifier `SHA256SUMS` sur Spark, puis renommer atomiquement le dossier hors
   de `.incoming`.
6. Ne supprimer aucun artefact local avant cette vérification.

Les anciens paquets et anciennes mesures restent des historiques, jamais une
preuve du commit courant.
