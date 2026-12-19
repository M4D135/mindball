# Voyage V3 : route Win32
Le programme Win32 normal utilise `Application(destinationVoyage(), true)`.
Le scénario de qualification du vieux menu garde le témoin non activé ; la
recette `--essai-reprise` vérifie également le vrai chemin produit avec un
dossier temporaire et un moteur réel, sans ouvrir de fenêtre :
- aucun point : départ capsules ; V2 existant : l'ancien départ est prioritaire ;
- au premier sas, le nouveau run enregistre exclusivement son V3 ;
- réouverture au sas (même graine/score, trajet local remis à zéro), ancien V2 toujours proposé ;
- V3 terminé synthétique : refus sans confirmation ou pour un point qui ne
  correspond plus, puis archive byte-for-byte et redémarrage après confirmation ;
- V3 corrompu : seul l'ancien reste autorisé et tous les octets sont conservés.

Le menu et le dispatcher utilisent `routevoyage::orienter`; la confirmation
relit le point achevé et le dépôt vérifie l'accord encore une fois sous mutex.
Le rendu, le format ancien, les collisions et la fréquence des capsules n'ont
pas été modifiés. Le branchement de l'ancien run garde ses propres sauvegardes.
Démarrer un nouveau V3 exige une écriture réussie ; remplacer l'ancien V3
achevé exige aussi une archive exacte non écrasante.

Qualification locale : test moteur sans QA (vrai premier sas, relance V3 et
retour V2), tests de table, compilation croisée PE et branche QA. Le dialogue,
les captures du menu et les écritures NTFS ne sont pas déclarés testés : la
recette Windows doit être exécutée sur le runner et non depuis le Mac.

## Concurrence et système de fichiers
Le CTest `depot_win32_v3_archive_et_concurrence` annonce le système de fichiers
du répertoire synthétique et ses attributs. Il lance le même PE enfant pendant
qu'un verrou réel est détenu par le parent, arme deux autres processus avec
barrière commune (un seul gagnant), puis en lance un troisième pour vérifier
les octets de l'archive, les reprises historiques et la graine exacte du gagnant.
Le lien cassé est créé si le système et le compte le permettent. Les codes
d'interdiction sont journalisés comme SKIP explicite pour ce seul cas, jamais
comme un test réussi. Les fautes inattendues et un processus bloqué font échouer
le CTest. Il reste à faire tourner le PE sur le runner Windows.

Le CTest `accueil_cockpit_windows` en mode QA essaie en plus le vrai écran du
profil arrivé : zone cliquable Recommencer à côté de l'ancien Voyage, puis
dialogue Win32 via Clic/Non et Clic/Oui. Non laisse le disque et la partie
intacts. Oui doit lancer le sas initial, enregistrer le nouveau point et
établir l'archive exacte, sans changer V2. Pas de modification du menu livré
dans ce complément.
