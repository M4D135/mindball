# Ricochey FERRO : préparation de la vente

Cet audit ne vaut pas certification. Les fichiers d'essai ne sont pas les paquets destinés à la vente.

| Chantier | Établi | Avant de vendre |
| --- | --- | --- |
| Mac, téléchargement direct | La version d'essai dispose d'un mécanisme manuel de mise à jour GitHub. Les exemplaires examinés sont signés ad hoc. | Compiler avec Developer ID et Hardened Runtime, notariser et agrafer le ticket au fichier distribué, vérifier l'installation et la mise à jour sur un Mac propre sous Gatekeeper. |
| Mac App Store | Le jeu fonctionne en natif. L'ancien paquet ne constitue pas un candidat App Store. | Construire un paquet distinct, sandboxé et signé pour la distribution Apple, sans procédure ni interface de mise à jour indépendante. Tester les sauvegardes, périphériques et accès réseau attendus dans la sandbox. |
| Windows Store | Un essai technique Direct3D sur WARP a exercé Voyage et Infini. | Vérifier clavier, manette et performances sur GPU réel. Configurer identité Partner Center et paquet Store (évaluer MSIX ou MSIXVC), puis valider installation, mise à niveau et sauvegardes en distribution privée. Windows PC ne valide pas Xbox console. |
| Droits et identité | 60 PNG matériaux et 12 GLB correspondent exactement aux manifestes de génération archivés au commit `8fba872`. Son et icône ont leur source dans le dépôt. Le nouveau décor lumineux est synthétisé par le code; les deux anciennes illustrations et le HDR précédent ne sont plus livrés. | Vérifier la titularité des fichiers, contributions, polices, visuels de vente et enregistrements éventuels; conserver les preuves et notices. Mener la recherche de disponibilité de Ricochey dans les marchés visés avant d'engager le nom. |
| Accessibilité | Le mode Confort et les réglages visuels/audio sont des fonctions réelles, pas une certification. | Mesurer clignotements, mires et motifs sur les passages les plus chargés, dans les deux modes. Vérifier les réglages en jeu, la navigation clavier/manette et les lecteurs d'écran avant toute déclaration en boutique. |
| Fiche, vie privée et âge | Les effets sont fictifs, avec des capsules à l'écran. Le canal Mac direct peut interroger GitHub pour rechercher une version. | Décrire honnêtement le contenu réel, le réseau, les données locales et l'absence de télémétrie uniquement après contrôle. Préparer URL de confidentialité accessible en boutique et dans le jeu, fiche d'assistance, questionnaires d'âge et coordonnées commerciales requises. |

## Décisions de diffusion

- **Canaux Mac séparés.** La règle [Apple App Review, § 2.4.5](https://developer.apple.com/app-store/review/guidelines/) interdit un autre mécanisme de mise à jour au Mac App Store; ne pas seulement désactiver son bouton. Voir [distribution macOS](https://developer.apple.com/macos/distribution/), [App Sandbox](https://developer.apple.com/documentation/security/app-sandbox) et [notarisation hors boutique](https://developer.apple.com/documentation/security/notarizing-macos-software-before-distribution/).
- **Windows : flight privé d'abord.** Voir le [guide de préparation Microsoft](https://learn.microsoft.com/en-us/windows/apps/publish/store-readiness-checklist), les [politiques Store](https://learn.microsoft.com/en-us/windows/apps/publish/store-policies) et le [parcours de publication de jeux](https://learn.microsoft.com/en-us/windows/apps/publish/whats-new-game-publishing). Pas d'allégation Xbox console sans port ni qualification.
- **Ressources, nom et descriptif.** Les références graphiques d'époque ne constituent pas une autorisation d'utiliser des compositions, logos ou personnages tiers. [Apple, § 5.2](https://developer.apple.com/app-store/review/guidelines/) et [EUIPO, recherche préalable](https://www.euipo.europa.eu/fr/trade-marks/before-applying/availability). Le titre voisin [Ricochet](https://store.steampowered.com/app/60/Ricochet/) existe; ce seul constat ne tranche pas la disponibilité de Ricochey.
- **Vente et classification.** [Accord Apple pour applications payantes](https://developer.apple.com/help/app-store-connect/manage-agreements/sign-and-update-agreements/), [déclaration commerçant UE](https://developer.apple.com/help/app-store-connect/manage-compliance-information/manage-european-union-digital-services-act-trader-requirements/) et [classification Apple](https://developer.apple.com/help/app-store-connect/reference/app-information/age-ratings-values-and-definitions/). Compléter aussi les informations fiscales, bancaires et questionnaires du canal Microsoft; ne présumer ni statut ni classement attribué.
- **Déclarations d'accessibilité vérifiées.** [Apple, critères Reduced Motion](https://developer.apple.com/help/app-store-connect/manage-app-accessibility/reduced-motion-evaluation-criteria/) et [Microsoft, photosensibilité et effets visuels](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/118). Ne revendiquer ni protection médicale ni conformité au vu du seul bouton Confort.

Ordre conseillé : qualification locale des paquets et sauvegardes → tests réels graphiques, commandes et confort → dossier de preuve des droits et fiches de confidentialité → validation en distribution privée → décision de mise en vente.

## Contrôle exécutable du paquet direct Mac

Le chemin de développement reste signé ad hoc. Le script de construction
accepte une identité locale sélectionnée par la variable
RICOCHEY_DEVELOPER_ID : il rejette les builds QA dans ce mode, vérifie le
type de certificat, applique Hardened Runtime et l’horodatage sécurisé.
L'envoi à Apple et le stapling ne sont pas déclenchés automatiquement.

Après la notarisation et l’ajout du ticket, lancer :

    bash source/ferro/verifier-distribution-mac.sh "/chemin/Ricochey.app"

Ce contrôle exige signature Developer ID, Team ID, Hardened Runtime,
horodatage, examen Gatekeeper et ticket joint. Le paquet aperçu doit être
rejeté, pas déclassé silencieusement. La mise à jour interne d’une version
signée vérifie aussi l’exigence désignée de la version déjà installée et
l’évaluation système du paquet candidat. Garder la build expérimentale
séparée jusqu’à validation de la chaîne commerciale réelle.

## Précontrôle Mac App Store séparé

Apple demande de servir les mises à jour via le Mac App Store pour une
app diffusée par cette boutique ([guideline 2.4.5(vii)](https://developer.apple.com/app-store/review/guidelines/#performance)).
Le profil de précontrôle retire le module GitHub de la compilation,
masque son bouton et applique App Sandbox sans permission réseau.
Il est signé ad hoc pour essais locaux uniquement :

    RICOCHEY_DISTRIBUTION=store-preflight bash source/ferro/construire.sh /tmp/ricochey-store

Ce profil ne remplace jamais le ZIP direct ni sa mise à jour interne.
Il ne constitue pas un paquet App Store : profils, signature de
distribution, validation sur compte acheteur et contrôle boutique en attente.

Vérification locale du profil séparé :

    bash source/ferro/verifier-preflight-store.sh /tmp/ricochey-store/Ricochey.app
