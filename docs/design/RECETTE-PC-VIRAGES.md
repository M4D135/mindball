# Ricochey Virages sur PC · candidat DXGI local

Extraire le ZIP entier dans un nouveau dossier. Le kit fonctionne sans installation. Le jeu installé et la version publique 0.1.9 restent séparés. Ne modifier ni la politique de sécurité Windows ni les paramètres SSH. Si un lancement est bloqué, conserver le message et s’arrêter.

## Contrôle automatique sans fenêtre visible

Jeu fermé, dans PowerShell à la racine du kit, utiliser un nom de dossier neuf pour chaque passage. Le script vérifie les 56 empreintes SHA-256, refuse le départ si Ricochey tourne déjà et interrompt son seul essai en cas de partie concurrente. Il émet des signaux de test en mémoire, sans sortie audio ni commandes sur le bureau.

```powershell
.\Verifier-Ricochey.ps1 -Candidat '.\candidat local' -Journaux '.\preuves-gpu' -MaterielVirages
```

Sans `-MaterielVirages`, les tests de Virages restent logiciels. Le contrôle classique `--essai` peut utiliser son propre repli WARP. Les anciens kits pouvaient afficher « materiel » pour Microsoft Basic Render Driver. Dans ce kit, lire les lignes CLASSIQUE puis DXGI dans direct3d/essai.log et warp/essai.log. Elles identifient le périphérique du rendu, le pilote demandé, le repli éventuel et le résultat du contrôle de l’adaptateur. La qualification de Virages se lit dans son propre journal. Une comparaison entre modes ne remplace jamais la lecture des deux preuves. Les deux parcours logiciels de Virages servent de témoins, avec capture WARP historique puis présentation DXGI par WARP. Le contrôle du matériel ajoute une demande D3D11 HARDWARE stricte. Un échec termine le test avec un code non nul. Consulter `materiel-virages/essai.log` même en cas d’échec.

Vérifier le nom DXGI, les identifiants du vendeur et du modèle, les drapeaux, le LUID et le niveau D3D. Un adaptateur signalé comme logiciel ou distant, ou le Microsoft Basic Render Driver, est refusé. Une VM peut présenter un adaptateur virtuel. Confirmer le modèle sur le PC physique. Les 1 010 appels Present du vol caché et le contrôle de réouverture ne mesurent aucune cadence affichée.

## Session sans bureau interactif

Sur le PC physique, la session SSH Windows 0 peut refuser la chaîne DXGI pour une fenêtre, même cachée, avec le code 0x887A0022. Pour tester le rendu dans une texture, choisir ce contrôle explicitement dans un autre dossier.

```powershell
.\Verifier-Ricochey.ps1 -Candidat '.\candidat local' -Journaux '.\preuves-texture' -MaterielVirages -SansPresentation
```

Cette option saute les essais de présentation et conserve les sept contrôles classiques et WARP de base. Elle ajoute le parcours sur texture en WARP et sur le périphérique matériel identifié par DXGI. La fin du travail GPU est vérifiée par une requête D3D11_QUERY_EVENT. Le vol complet produit 1 010 images sans lecture CPU. Deux passages séparés enregistrent huit captures RGB chacun, à comparer entre WARP et le GPU. Les journaux doivent indiquer zéro Present. La recette qui utilise une vraie chaîne DXGI ne change jamais automatiquement de cible après un échec. L’écran, la fréquence affichée et les périphériques restent à contrôler localement.

## Essai visible, uniquement devant le PC libre

Après le contrôle, garder le jeu installé fermé. Utiliser un fichier de journal neuf. La commande ouvre le menu du candidat. Choisir V ou Y et vérifier le libellé D3D11 HARDWARE. Pour quitter le vol, revenir au pont par T ou Y avant de fermer.

```powershell
& '.\candidat local\Ricochey.exe' --virages-gpu --journal "$PWD\vol-gpu.log"
```

Le journal doit indiquer `D3D_DRIVER_TYPE_HARDWARE`, `refus=0`, le bon adaptateur, `sync=1` et `lectures=0` en fin de vol. Le rendu interne reste à 640 × 414 avec matériaux diagnostiques, étiré entre les deux bandes de commandes. Suivre ESSAI-MANUEL.md. Pour comparer la même présentation en logiciel, utiliser `--virages-warp-direct` avec un autre journal. Un double-clic sans option utilise également WARP en présentation directe. La copie CPU historique est réservée au témoin caché. Sans chemin de journal explicite, le lancement interactif écrit dans %TEMP% sous le nom Ricochey-DXGI-PID-COMPTEUR.log. Aucune de ces commandes ne qualifie à elle seule la fluidité à l’écran, l’écoute ou la manette physique.

## Ancien kit WARP du 20 décembre 2026, source 69ef69c

- [Contrôle de l’archive](https://github.com/M4D135/ricochey-pack/actions/runs/50559723579) sur Windows Server 2022. Onze passages réussis avec les quatre essais supplémentaires de CI. Les 2 018 commandes et 27 événements audio concordent avec les références. Les huit captures en vol sont identiques aux captures du candidat initial.
- [Qualification étendue](https://github.com/M4D135/ricochey-pack/actions/runs/50559519179) avec 59 tests CTest et 14 contrôles spécifiques aux virages, sans échec ni test ignoré. Les comparaisons des rendus et des masques passent.
- Le manifeste historique fourni dans cet ancien kit correspond uniquement aux 56 fichiers de l’archive Ricochey-Virages-Windows du run 50558842672. Sa somme SHA-256 est 80fa343656ca8f78c9a05979851f642fc42bdbae3a9d7d87646c988a8520852e. La référence à l’artefact hébergé du workflow est limitée par sa durée de conservation. L’essai local fonctionne sans téléchargement de cet artefact si le candidat est déjà extrait.
