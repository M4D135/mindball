# Ricochey QA sur Windows · Profil de test

Extraire le ZIP entier dans un dossier neuf. Vérifier l’empreinte reçue, conserver Ressources à côté de **Ricochey-Test.exe** puis double-cliquer sur ce fichier. La fenêtre indique « Ricochey QA · Profil de test · 0.1.11 (56) ». La version désigne la base du kit. Le fichier Commit.txt identifie la révision testée. Respecter les avertissements de Windows pour ce binaire de test sans signature Authenticode.

Choisir **1** pour Voyage, **2** pour Infini ou **D** pour Démo. Viser à la souris. Le clic gauche ou Espace sert et avance. Le clic droit ou S accélère. Échap met en pause. R reprend le dernier sas, T ramène au pont.

Le point de Voyage reste dans **%LOCALAPPDATA%\Ricochey-Essai-Attentes** entre deux ouvertures, y compris si le kit change de dossier. Le son, Confort, la langue et la croisière rapide sont propres à la session. Aucun compte supplémentaire à créer. Le jeu installé garde ses fichiers et ses réglages. Pour repartir de zéro après fermeture, renommer seulement le dossier Ricochey-Essai-Attentes et conserver cette copie.

Si le dossier de test est inaccessible ou redirigé par une jonction, le kit refuse de démarrer. Les fichiers de sauvegarde partagés par lien ou redirigés sont refusés à l’ouverture. Ne pas déplacer ni rediriger les fichiers pendant une partie. Le kit ne protège pas contre une modification malveillante du système de fichiers pendant son exécution.

Le journal facultatif se lance avec l’option `--diagnostic-gel`. Le fichier Gel-C1.csv du dossier de test contient uniquement des phases, durées et compteurs bornés. Un journal existant doit être conservé sous un autre nom avant une nouvelle mesure. L’option `--warp` sert aux tests logiciels en machine virtuelle. Elle ne qualifie pas la carte graphique du PC.
