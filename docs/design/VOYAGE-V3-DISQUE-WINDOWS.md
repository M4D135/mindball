# Sous-lot Windows : route et dépôt V3

Le décideur portable est celui du Mac 3db5ea8 : un V3 actif peut être repris,
et l'ancien Voyage peut rester une action distincte ; une V3 illisible est
protégée ; recommencer une V3 terminée demande confirmation. Le fichier
V3 est le seul fichier que touche le dépôt Win32. Sous mutex de session,
il relit et compare le point attendu avant chaque écriture. Un redémarrage
confirmé archive les octets via lien dur sur le même volume avant le
remplacement atomique. Un nom d'archive préexistant est seulement accepté
s'il s'agit encore du même fichier NTFS (récupération d'une interruption).
Une archive simplement identique en contenu est refusée.

Les tests du décideur passent sur le noyau portable. Le banc disque Windows
crée un profil synthétique et couvre annulation, point concurrent obsolète,
archive étrangère, reprise après liaison, corruption et conservation V1/V2.
Il est compilé et inscrit en CTest, mais non exécuté hors de Windows.
L'ordre de persistance du répertoire lors d'une coupure matérielle et les
volumes ne prenant pas en charge les liens durs ne sont pas certifiés.

Le dépôt et les décisions sont prêts pour le raccord. Ce sous-lot ne change
pas les menus, ne sort pas le moteur V3 du mode QA, ne touche à aucune
sauvegarde utilisateur et ne publie pas de paquet.
