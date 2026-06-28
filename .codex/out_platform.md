Lecture seule uniquement, aucun fichier modifié.

**Findings**

1. **MOYENNE** — `source/godot/platform/audio.gd:216`  
   L’enveloppe attaque à 0, mais la fin ne revient jamais à 0 : à la dernière frame, l’exponentielle vaut encore environ `exp(-5)`. Le stream s’arrête donc sur un échantillon non nul, surtout audible sur `W_SQUARE`, `W_SAW` et bruit.  
   **Correction :** ajouter une release courte, par exemple multiplier `env` par un fade-out sur les 5-10 dernières ms, ou garantir `buf[-N..] -> 0`.

2. **MOYENNE** — `source/godot/platform/audio.gd:174`, `source/godot/platform/audio.gd:257`, `source/godot/platform/audio.gd:268`  
   Chaque événement alloue un `PackedFloat32Array`, un `PackedByteArray` et un nouvel `AudioStreamWAV`. Sur mobile/iOS, les rafales de collisions peuvent créer du CPU/Garbage Collector sur le thread principal.  
   **Correction :** pré-rendre/cacher par `type + matériau + buckets speed/depth/pan`, ou au moins cacher le mono PCM et ne recalculer que gain/pan.

3. **BASSE** — `source/godot/platform/audio.gd:263`  
   Le code clippe en dur après `MASTER`, sans normalisation ni limiteur global. Les sons unitaires semblent plutôt conservateurs, mais plusieurs `AudioStreamPlayer` simultanés peuvent clipper le bus Master.  
   **Correction :** scanner le pic avant conversion PCM et appliquer un gain de sécurité, ou ajouter un limiteur/soft-clip sur bus audio.

4. **MOYENNE** — `source/godot/platform/audio.gd:79`  
   Le debounce est seulement par `type`. Deux impacts légitimes du même type en multiball, mais avec matériau/pan/depth différents, sont supprimés pendant 25 ms.  
   **Correction :** clé de debounce plus fine (`type + mat + zone/pan`) ou limite par frame/voix au lieu d’ignorer tous les doublons.

5. **BASSE** — `source/godot/platform/audio.gd:103`  
   `game.gd` émet aussi `perfect`, mais `AudioFx` le laisse tomber silencieusement. Si c’est voulu, il manque un commentaire/test explicite ; sinon le feedback audio clutch est absent.  
   **Correction :** mapper `perfect` vers un son dédié ou vers une variante de `paddle`.

6. **MOYENNE** — `source/godot/platform/audio.gd:21`  
   Il n’y a pas de musique dans `AudioFx`, seulement des SFX. La demande “musique à l’écran titre, pas en jeu” n’est donc pas réellement respectée ni configurable : il n’y a aucune musique titre, aucun état `title/playing`, aucun fade.  
   **Correction :** ajouter une API claire `set_music_mode(status)` ou `set_title_music_enabled()`, appelée depuis `main.gd` sur changement de statut ; jouer uniquement en `title`/éventuellement `intro`, stop/fade en `ready/playing/gameover`.

7. **BASSE** — `source/godot/platform/audio.gd:180`, `source/godot/platform/audio.gd:183`  
   Thread-safety correcte dans l’usage actuel, car `main.gd` appelle depuis `_process`, mais `AudioFx` manipule des Nodes et `_pool` directement. Si le core passe un jour en worker thread, ce ne sera pas sûr.  
   **Correction :** garder l’audio strictement main thread, ou faire une file d’événements consommée par `_process`.

8. **HAUTE** — `source/godot/platform/storage.gd:49`  
   En cas de JSON corrompu/partiel, `load_profile()` retourne un profil par défaut et ignore tout `.tmp` ou backup éventuel. La prochaine sauvegarde peut écraser définitivement la progression avec un profil neuf.  
   **Correction :** garder un `.bak` validé, charger dans l’ordre `profile -> tmp/new validé -> bak`, puis mettre le fichier corrompu en quarantaine.

9. **MOYENNE** — `source/godot/platform/storage.gd:63`, `source/godot/platform/storage.gd:73`  
   Le pattern `.tmp + rename` est bon, et Godot documente que `rename()` écrase la destination si possible. Mais “réellement atomique” n’est pas garanti jusqu’au niveau crash/power-loss : `close()` flush le buffer, sans garantie fsync fichier + dossier.  
   **Correction :** documenter “best effort”, ajouter backup + vérification post-écriture ; si la durabilité iOS devient critique, prévoir un wrapper natif/fsync.

10. **MOYENNE** — `source/godot/platform/storage.gd:50`  
   Pas de migration de schéma visible. `Progression` force `"v": 1`, mais il n’y a pas de chemin `v1 -> v2`.  
   **Correction :** introduire `CURRENT_VERSION`, `migrate(raw)` avant `from_dict`, migrations séquentielles testées.

11. **BASSE** — `source/godot/platform/storage.gd:58`, `source/godot/main.gd:106`  
   `save_profile()` retourne `false`, mais `main.gd` ignore le résultat. Une erreur disque/sandbox passe silencieusement.  
   **Correction :** journaliser l’échec, garder un flag dirty, réessayer au prochain frame/quit/background.

12. **BASSE** — `source/godot/platform/storage.gd:27`  
   Données non sensibles actuellement : score, shards, skins, difficulté. Le JSON est modifiable par l’utilisateur, mais sur iOS `user://` est dans le sandbox applicatif.  
   **Correction :** ne jamais y stocker secret/IAP fiable ; si économie monétisée, ajouter validation serveur ou HMAC avec clé en Keychain.

**TOP 5**

1. Ajouter récupération corruption avec `.bak` validé avant d’écraser une progression.  
2. Ajouter release fade-out audio pour supprimer les clicks/pops de fin.  
3. Réduire les allocations audio par cache/prérendu, surtout pour iOS.  
4. Clarifier/implémenter la musique titre uniquement, configurable et stoppée en jeu.  
5. Ajouter vraie migration de schéma `Storage/Progression`.

Références Godot vérifiées : `AudioStreamWAV` supporte PCM 16-bit/mix rate/stereo, `DirAccess.rename()` écrase la destination si possible, `FileAccess.close()` flush automatiquement, et `user://` est prévu pour les données persistantes et writable, avec dossier mobile propre à l’app.  
Sources : https://docs.godotengine.org/en/stable/classes/class_audiostreamwav.html, https://docs.godotengine.org/en/stable/classes/class_diraccess.html, https://docs.godotengine.org/en/stable/classes/class_fileaccess.html, https://docs.godotengine.org/en/stable/tutorials/io/data_paths.html.