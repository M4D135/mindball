# Virages futurs : témoins CPU Windows, hors produit

Le candidat de départ est c2c764b. Les noyaux et tests sont repris sans
adaptation de 831ee16 et de ses ancêtres 0f4d19a, 6def403, 14c7620.
Aucun source AppKit, NSEvent, Metal ni portage graphique n'est importé.
Le jeu Win32 normal ne compile et ne lie aucun de ces bancs. Le temps
fixe, les assertions et les comparaisons de position XYZ sont conservés.

Sous Windows avec MSVC et Python installé :

```powershell
cmake -S source/ferro/windows -B build-virages-cpu -A x64 -DRICOCHEY_VIRAGES_CPU_QA=ON
cmake --build build-virages-cpu --config Release --target ControlesViragesCPU --parallel
ctest --test-dir build-virages-cpu -C Release -R '^virages_cpu_' --output-on-failure
```

Ne pas compiler la cible `Ricochey` : ce contrôle produit neuf consoles
CPU et ne nécessite ni Direct3D, ni WARP, ni affichage, ni profil.
Pour vérifier les empreintes des recettes Mac d'origine, comparer les
sources importées avec les blobs de 831ee16, et les sorties locales avec
les archives Mac au même SHA. Ces tests sauvegardent la distinction
entre blocage du bord, perte de coque pincée et trajet autonome de la
bille, pas une preuve d'absence de régression de la partie publique.

Reste à écrire une passerelle QA Win32 pour les vraies entrées, la
géométrie souple et son repère orthonormal, le plan de la caméra durant
le virage, les passages et leur phase partagée, ainsi que l'affichage
du plateau, de la coque et de la bille après perte. Il faudra comparer
les mêmes positions et événements (dont XYZ) d'abord hors écran avec
Direct3D, puis sur un PC physique. Aucun passage du noyau expérimental
dans la physique publique n'est justifié par ce seul contrôle.
