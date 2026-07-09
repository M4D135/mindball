# RICOCHEY — Balayage de difficulté de la campagne officielle 50

Date : 2026-07-09
Pack analysé : `levels/ricochey_official_50_20260705.json` (« Ricochey IA 50 », 50 niveaux, embarqué via `core/official_levels.gd`).
Outil de mesure : bot de démo **honnête** (`core/demo_bot.gd`, `human_speed=true`, `avoid_obstacles=true`) — il joue à vitesse de raquette finie et **rate parfois**, il ne triche jamais.

## Verdict global

**Aucun niveau n'est cassé.** Les 50 niveaux sont finissables par le bot honnête, avec 3 vies seulement (sans `infiniteLives`), et le restent même en dégradant fortement la vitesse de raquette bien en dessous d'un humain normal. **Aucune correction n'a été appliquée** — c'est le résultat honnête attendu quand le contenu tient. Ce document est purement analytique.

Tests : **22/22 verts avant** (baseline). Aucune donnée de niveau n'ayant été touchée, ils restent **22/22 verts** (aucun golden à régénérer).

## Méthode

1. `tests/qa_generated_50_sweep.gd` — chaque niveau démarré en isolation, **3 vies**, `infiniteLives=false`, bot honnête. Réussite = franchir le stage. Mesures : morts, `steps` (1 step = `FIXED_DT` = 1/120 s → durée = steps/120).
2. Balayages de robustesse : on répète le sweep en **abaissant la vitesse de raquette** du bot (`--pad-speed`) de 3200 (référence du sweep) vers 2600 (défaut « humain » du bot), 2000, puis 1600 u/s. Plus la vitesse est basse, plus le bot rate : ça révèle les niveaux fragiles.
3. Audit **structurel** (Python sur le JSON) : par niveau, nombre de murs/obstacles, solides indestructibles, hazards (électrique/guillotine), éléments mobiles, aimants, aire du plus petit trou, vies dispo. Recoupe la mesure comportementale.
4. Garde-fous existants confirmés verts : `test_official_campaign.gd` (passabilité structurelle de chaque mur + smoke bot jusqu'au stage 5) et `test_generated_50_audit.gd` (diversité + tri des murs + trous franchissables + espacement mini 900).

## Courbe de difficulté — sweep de référence (raquette 3200 u/s, 3 vies)

Toutes les lignes = **FRANCHI**. `s` = durée en secondes (steps/120).

| Niv | steps | s | morts | | Niv | steps | s | morts |
|----:|------:|-----:|:-----:|---|----:|------:|-----:|:-----:|
| 01 | 2338 | 19.5 | 0 | | 26 | 2621 | 21.8 | 0 |
| 02 | 2184 | 18.2 | 0 | | **27** | **5117** | **42.6** | **1** |
| 03 | 2413 | 20.1 | 0 | | 28 | 3745 | 31.2 | 0 |
| 04 | 2155 | 18.0 | 0 | | 29 | 4861 | 40.5 | 0 |
| 05 | 2707 | 22.6 | 0 | | 30 | 2927 | 24.4 | 0 |
| 06 | 2403 | 20.0 | 0 | | 31 | 4486 | 37.4 | 0 |
| 07 | 2431 | 20.3 | 0 | | 32 | 4465 | 37.2 | 0 |
| 08 | 2168 | 18.1 | 0 | | 33 | 4081 | 34.0 | 0 |
| 09 | 2557 | 21.3 | 0 | | 34 | 3974 | 33.1 | 0 |
| 10 | 2190 | 18.3 | 0 | | 35 | 3874 | 32.3 | 0 |
| 11 | 3057 | 25.5 | 0 | | 36 | 5159 | 43.0 | 0 |
| 12 | 2303 | 19.2 | 0 | | 37 | 4014 | 33.5 | 0 |
| 13 | 2477 | 20.6 | 0 | | 38 | 4976 | 41.5 | 0 |
| 14 | 2321 | 19.3 | 0 | | **39** | **7150** | **59.6** | **1** |
| 15 | 2805 | 23.4 | 0 | | 40 | 3679 | 30.7 | 0 |
| 16 | 3190 | 26.6 | 0 | | 41 | 5507 | 45.9 | 0 |
| 17 | 3075 | 25.6 | 0 | | 42 | 4472 | 37.3 | 0 |
| 18 | 2427 | 20.2 | 0 | | 43 | 4733 | 39.4 | 0 |
| 19 | 2982 | 24.9 | 0 | | 44 | 4717 | 39.3 | 0 |
| 20 | 2537 | 21.1 | 0 | | 45 | 4104 | 34.2 | 0 |
| 21 | 2970 | 24.8 | 0 | | 46 | 4477 | 37.3 | 0 |
| 22 | 2868 | 23.9 | 0 | | 47 | 5017 | 41.8 | 0 |
| 23 | 3020 | 25.2 | 0 | | 48 | 3533 | 29.4 | 0 |
| 24 | 2435 | 20.3 | 0 | | 49 | 4793 | 39.9 | 0 |
| 25 | 3515 | 29.3 | 0 | | 50 | 3595 | 30.0 | 0 |

Moyenne de durée par décile : **L1‑10 ≈ 19.9 s**, L11‑20 ≈ 23.0 s, L21‑30 ≈ 28.9 s, L31‑40 ≈ 38.7 s, L41‑50 ≈ 37.5 s.

La courbe **monte régulièrement** puis se stabilise sur un plateau haut (L31‑50). C'est une progression saine.

## Robustesse — où le bot commence à mourir quand on ralentit la raquette

Niveaux ayant coûté ≥ 1 mort selon la vitesse de raquette (tous restent FRANCHIS) :

| pad-speed | Niveaux avec mort |
|----------:|-------------------|
| 3200 (réf.) | 27, 39 |
| 2600 (humain) | 27, 36, 38, 39 |
| 2000 | 27, 38, 41, 46, 50 |
| 1600 (lent) | 27, 48 |

**Lecture** : même à 1600 u/s (raquette bien plus lente qu'un joueur normal), tout passe avec ≤ 1 mort. La marge est confortable. Le seul niveau qui coûte une vie à **toutes** les vitesses testées est le **27** → c'est le pic de difficulté local le plus net et le plus reproductible.

## Audit structurel (recoupement)

Rampe propre et **monotone**, sans anomalie :

- Murs par niveau : 4 (L1) → 10 (L37‑50), croissance graduelle.
- Longueur (`span`) : 11200 (L1) → 17338 (L50).
- Obstacles : 2 → 11 ; solides indestructibles : 2 → 8 ; hazards : 0 avant L23, puis 1‑3 en fin.
- Éléments mobiles : 0 en début, jusqu'à 15 en fin.
- Plus petit trou observé : aire ≈ 33 797 (L41), soit ~184 u de côté > diamètre balle (80 u) → structurellement franchissable partout (confirmé par `test_official_campaign` / `opening_admits`).
- Vies (powerups « life ») distribuées ~1 tous les 4 niveaux, plus denses en fin (L37, 40, 41, 49×2) là où c'est plus long → dosage cohérent.

Aucun pic structurel aberrant : les niveaux « lents » pour le bot (27, 39, 41, 47) le sont par **accumulation** (murs mobiles + solides + aimants) et non par un obstacle géométriquement piégeux.

## Classification demandée

### (a) Niveaux injouables / bloquants (BUG de design)
**AUCUN.** Le bot honnête finit les 50 niveaux avec 3 vies, y compris à raquette dégradée. Rien à corriger.

### (b) Pics de difficulté aberrants (jouables mais durs — NON modifiés, recommandations seulement)
- **L27** — pic le plus net : ~42 s, seul niveau qui coûte une mort à **toutes** les vitesses. Nettement au‑dessus de ses voisins (L26 ≈ 21.8 s, L28 ≈ 31.2 s). Cause : combinaison 8 murs + 5 solides + hazard + aimants qui multiplie les allers‑retours.
- **L39** — durée maximale du pack (~60 s, +1 mort à la réf.), au‑dessus de ses voisins (L38 ≈ 41 s, L40 ≈ 31 s).
- Pics secondaires plus doux : L36 (~43 s), L41 (~46 s), L47 (~42 s). Cohérents avec le plateau de fin, pas aberrants.

Ce sont des choix de **design de David** : jouables, donc **laissés intacts**.

### (c) Niveaux triviaux
- **L1‑L5, L8, L10, L12, L14** : < 20 s, 0 mort, structure minimale (4‑5 murs, pas de hazard). Normal pour un tutoriel implicite / montée en puissance. Le début est volontairement doux.

## Recommandations de rééquilibrage (à l'appréciation de David — NON appliquées)

1. **L27** : si David trouve le pic trop tôt/brutal vs ses voisins, le déplacer légèrement plus loin dans la campagne (échanger avec un niveau ~L31‑33) OU y ajouter une vie (il n'en a aucune, contrairement à L25 et L29 qui l'entourent). Correctif de confort, pas de bug.
2. **L39** : le plus long du pack. Si la longueur gêne, réduire `span` de ~1000‑1500 (il est à 15090) ou retirer 1 mur mobile. Optionnel.
3. **Milieu de campagne (L27‑L41)** : c'est là que la difficulté « saute » le plus (21 s → 46 s en une dizaine de niveaux). Lisser en intercalant 1‑2 respirations courtes ne changerait pas le plafond mais adoucirait la pente. Purement esthétique.
4. **Rien d'urgent** : la campagne est équilibrée et sûre en l'état.

## Reproduire

```bash
cd source/godot
# Sweep de référence (3 vies, bot honnête)
/Applications/Godot.app/Contents/MacOS/Godot --headless --path . --script res://tests/qa_generated_50_sweep.gd
# Robustesse (raquette dégradée)
... --script res://tests/qa_generated_50_sweep.gd -- --pad-speed=2600
# Un seul niveau, verbeux (détail des morts)
... --script res://tests/qa_generated_50_sweep.gd -- --only=27
# Suite complète
GODOT=/Applications/Godot.app/Contents/MacOS/Godot ./run-tests.sh   # 22/22
```
