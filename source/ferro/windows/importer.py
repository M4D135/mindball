"""Prépare le paquet intermédiaire pour le PC avec les sources locales."""
from pathlib import Path
import plistlib
import re
import sys
import subprocess
from inventaire import ferro, plans, verifier_plans

dossier = Path(sys.argv[1])
verifier_plans()
contenu = dossier / "Contents"
ressources = contenu / "Resources"
trip = Path(__file__).resolve().parents[1] / "essai/trip"
construction = (trip / "construire.sh").read_text(encoding="utf-8")
version = {}
for k in ("CFBundleIdentifier", "CFBundleShortVersionString", "CFBundleVersion"):
    version[k] = re.search(rf"<key>{k}</key><string>([^<]+)</string>", construction)[1]
subprocess.run(['bash', ferro / 'ressources-ferro.sh', 'preparer', ressources, dossier / 'obj'], check=True)
fichiers = {'Pont-R01.jpg': (ferro / 'ressources/Pont-R01.jpg').read_bytes()}
fichiers['MENTIONS.txt'] = (trip / 'MENTIONS.txt').read_bytes()
for nom, chemin in plans.items():
    fichiers[nom] = chemin.read_bytes()
for nom, donnees in fichiers.items():
    f = ressources / nom
    f.parent.mkdir(parents=True, exist_ok=True)
    f.write_bytes(donnees)
(contenu / "Info.plist").write_bytes(plistlib.dumps(version))
print("Paquet préparé depuis FERRO et les plans de Mindball")
