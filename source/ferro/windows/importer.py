"""Réutilise uniquement les ressources communes du paquet publié sur Mac."""
from hashlib import sha256
from pathlib import Path
import plistlib
import re
import sys
import zipfile
from inventaire import historiques, plans, verifier_plans

archive, dossier = map(Path, sys.argv[1:])
verifier_plans()
contenu = dossier / "Contents"
ressources = contenu / "Resources"
trip = Path(__file__).resolve().parents[1] / "essai/trip"
construction = (trip / "construire.sh").read_text(encoding="utf-8")
version = {}
for k in ("CFBundleIdentifier", "CFBundleShortVersionString", "CFBundleVersion"):
    version[k] = re.search(rf"<key>{k}</key><string>([^<]+)</string>", construction)[1]
entete = 'Trip.app/Contents/Resources/'
fichiers = {}
with zipfile.ZipFile(archive) as z:
    for info in z.infolist():
        if info.is_dir() or not info.filename.startswith(entete):
            continue
        nom = info.filename[len(entete):]
        if nom in historiques:
            if nom in fichiers or info.file_size > 16 * 1024**2 or len(fichiers) >= 75:
                raise ValueError(nom)
            fichiers[nom] = z.read(info)
somme = sha256(b"".join(n.encode() + b"\0" + sha256(fichiers[n]).digest() for n in sorted(fichiers)))
print("Ressources Mac", len(fichiers), somme.hexdigest(), sorted(set(historiques) - fichiers.keys()))
if len(fichiers) != 75 or somme.hexdigest() != "d6e97a2862c7bee9149c7d01a486b0464d5a6899bedc67af5e98c79bddd4c6ee":
    raise ValueError("Ressources différentes de la référence. Reconstruire depuis le Mac.")
# Après contrôle de l'archive historique, prendre la notice du jeu actuel.
fichiers['MENTIONS.txt'] = (trip / 'MENTIONS.txt').read_bytes()
for nom, chemin in plans.items():
    fichiers[nom] = chemin.read_bytes()
for nom, donnees in fichiers.items():
    f = ressources / nom
    f.parent.mkdir(parents=True, exist_ok=True)
    f.write_bytes(donnees)
(contenu / "Info.plist").write_bytes(plistlib.dumps(version))
print(len(fichiers), "ressources importées, dont la notice à jour")
