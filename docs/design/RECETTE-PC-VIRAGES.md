# Vérification locale de Ricochey sous Windows

Le script est réservé au candidat Virages du 20 décembre 2026, construit depuis la source 69ef69c. Il vérifie les 56 fichiers de l’archive avant de démarrer. Il n’installe rien, n’ouvre aucun port et n’envoie aucun résultat. Les dossiers de test sont neufs et séparés du profil du joueur.

Dans le kit extrait, depuis une console PowerShell avec le jeu fermé et un nouveau dossier de journaux disponible, lancer la commande suivante si la politique locale autorise les scripts.

```powershell
.\Verifier-Ricochey.ps1 -Candidat '.\candidat local' -Journaux '.\preuves'
```

Ne modifier ni la politique de sécurité Windows ni les paramètres SSH. En cas de blocage, garder le message exact. Le script refuse le départ si Ricochey est ouvert et arrête son propre essai si une autre instance démarre. Il ne ferme aucune partie existante.

Les contrôles se font hors écran, sans sortie audio ni injection sur le bureau. Le mode étendu CI est réservé aux machines de test. Le journal bilan.txt précise si le test Direct3D du jeu classique a pu initialiser le matériel ou a utilisé le repli WARP. Le parcours Virages utilise toujours WARP. Les sept passages vérifient le rendu initial, son témoin WARP, la reprise sur données temporaires, le menu clavier, la manette simulée, le mode muet avec Confort et la cadence hors écran. Les lignes TRACE du parcours sont comparées à l’intérieur d’une même machine.

Les rapports sont dans le dossier de journaux demandé. Chaque sous-dossier contient essai.log et, selon le test, des captures. Un succès automatique ne valide ni le taux d’images affichées, ni la manette branchée, ni les haut-parleurs. Le document ESSAI-MANUEL.md couvre ces points.

## Exécution témoin du 20 décembre 2026

- [Contrôle de l’archive](https://github.com/M4D135/ricochey-pack/actions/runs/50559723579) sur Windows Server 2022. Onze passages réussis avec les quatre essais supplémentaires de CI. Les 2 018 commandes et 27 événements audio concordent avec les références. Les huit captures en vol sont identiques aux captures du candidat initial.
- [Qualification étendue](https://github.com/M4D135/ricochey-pack/actions/runs/50559519179) avec 59 tests CTest et 14 contrôles spécifiques aux virages, sans échec ni test ignoré. Les comparaisons des rendus et des masques passent.
- Le fichier candidat.json correspond uniquement aux 56 fichiers de l’archive Ricochey-Virages-Windows du run 50558842672. Sa somme SHA-256 est 80fa343656ca8f78c9a05979851f642fc42bdbae3a9d7d87646c988a8520852e. La référence à l’artefact hébergé du workflow est limitée par sa durée de conservation. L’essai local fonctionne sans téléchargement de cet artefact si le candidat est déjà extrait.
