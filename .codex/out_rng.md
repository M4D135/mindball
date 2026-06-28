**Synthèse**

Je n’ai rien modifié. Revue statique uniquement: Godot n’est pas disponible dans le PATH, donc je n’ai pas pu relancer les tests headless.

Le coeur `RNG.imul` / `chunk_rng` / `next` est correctement porté pour l’arithmétique uint32: les masques gardent les valeurs dans `0..0xFFFFFFFF`, donc les `>>` GDScript ne divergent pas de `>>>` JS tant que les valeurs sont masquées avant shift, ce qui est le cas ici. Le risque résiduel principal est `hash_seed` sur seeds Unicode non-BMP.

**Findings**

1. **MOYENNE** — [source/godot/core/rng.gd:24](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/rng.gd:24)  
   `hash_seed` itère avec `String.length()` + `unicode_at(i)`. JS `charCodeAt` itère des unités UTF-16. Pour ASCII et BMP simple, c’est identique. Pour un seed avec emoji / caractère hors BMP, Godot hash un code point, JS hash deux surrogates UTF-16.  
   **Correction:** soit garantir/valider des seeds ASCII, soit implémenter une itération UTF-16 compatible `charCodeAt`.

2. **HAUTE** — [source/godot/core/progression.gd:97](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/progression.gd:97)  
   `_int_in` fait `int(n)` avant de clamp. Une valeur corrompue finie mais gigantesque (`"1e100"`, `1e100`) peut dépasser l’int64 avant d’être bornée. Pour un module qui promet “jamais d’exception”, c’est fragile.  
   **Correction:** tester `is_finite(n)`, puis clamp en float avant conversion: `if n <= mn return mn`, `if n >= mx return mx`, puis seulement `int(n)`.

3. **MOYENNE** — [source/godot/core/stagecode.gd:47](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/stagecode.gd:47)  
   `decode` parse une chaîne base36 de longueur arbitraire avant rejet d’intégrité. Un code très long composé uniquement de `[0-9A-Z]` peut faire grossir `result` au-delà de l’int64.  
   **Correction:** après normalisation, rejeter immédiatement si `norm.length() != 7` ou si un caractère n’est pas base36 ASCII, puis parser.

4. **MOYENNE** — [source/godot/core/progression.gd:261](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/progression.gd:261)  
   `apply_run` convertit directement `score`, `stageReached`, `wallsBroken` via `int(_js_number(...))`, sans finite check ni borne. Un run corrompu peut créer des gains négatifs, NaN-conversion fragile, ou pousser le profil hors bornes en mémoire.  
   **Correction:** normaliser le run avec les mêmes garde-fous que le profil, puis clamp les champs cumulés après mutation.

5. **BASSE** — [source/godot/core/progression.gd:153](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/progression.gd:153)  
   `achievements` filtre les ids connus mais ne déduplique pas. Un profil corrompu avec `["first", "first"]` reste non canonique.  
   **Correction:** dédupliquer, idéalement dans l’ordre `ACHIEVEMENT_DEFS`.

6. **BASSE** — [source/godot/core/progression.gd:81](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/progression.gd:81)  
   `_js_number` n’est pas une émulation complète de JS `Number()`: par exemple `Number([true])` vaut `NaN` en JS, ici ça devient `1`; `Number("0x10")` vaut `16` en JS, ici probablement `NaN`.  
   **Correction:** soit documenter une coercition volontairement restreinte, soit ajouter une émulation plus fidèle et des tests de parité.

7. **BASSE** — [source/godot/core/stagecode.gd:77](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/stagecode.gd:77)  
   Le check `encode(seed, i) == norm` garantit la forme canonique, pas la détection de faute de frappe. Un code altéré peut devenir un autre stage valide. Ce n’est pas une collision de l’encodeur, c’est l’absence de checksum.  
   **Correction:** ajouter checksum/version si la détection d’erreur utilisateur est requise. À ne pas faire si la parité TS actuelle prime.

**Points Validés**

- `RNG.imul` ([source/godot/core/rng.gd:12](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/rng.gd:12)) est correct pour le low32 de `Math.imul`: découpage 16 bits, pas d’overflow int64, résultat uint32.
- `next` ([source/godot/core/rng.gd:39](/Users/david/Projets/RICOCHEY_PACK/source/godot/core/rng.gd:39)) ne souffre pas du piège `>>` vs `>>>`, car `a` et `t` restent positifs après masquage.
- `stagecode` est bijectif sur le domaine utile: `CODE_MIX` est impair, donc inversible modulo `2^32`; `seed xor` est bijectif; base36 canonique 7 chars; pas de collisions pour `0..MAX_STAGE_INDEX`.

**Verdict**

Le RNG est sûrement bit-exact vs JS pour seeds ASCII et entrées uint32/int64 raisonnables. Il n’est pas prouvablement bit-exact pour seeds Unicode arbitraires à cause de `unicode_at` vs `charCodeAt`.

**TOP 5**

1. Corriger ou verrouiller `hash_seed` sur UTF-16/ASCII.
2. Corriger `_int_in` pour clamp avant `int(n)`.
3. Ajouter une validation longueur/charset avant `_parse_base36`.
4. Saniter `apply_run` ou documenter strictement sa précondition “run trusted”.
5. Ajouter golden tests avec seed Unicode non-BMP, très grands nombres de progression, et codes stage très longs.