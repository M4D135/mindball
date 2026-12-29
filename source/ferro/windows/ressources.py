"""Importer uniquement les ressources d'exécution de Mindball depuis le même paquet Mac."""
import plistlib
import re
import shutil
import sys
from hashlib import sha256
from inventaire import empreintes, noms, plans, verifier_plans
from filecmp import cmp
from pathlib import Path

app, sortie, version = map(Path, sys.argv[1:])
verifier_plans()
contenu = app / 'Contents'
source = contenu / 'Resources'
with (contenu / 'Info.plist').open('rb') as fichier:
    infos = plistlib.load(fichier)
if infos['CFBundleIdentifier'] != 'fr.estrasse.mindball':
    raise ValueError('Ce paquet ne correspond pas à Mindball.')
v = infos['CFBundleShortVersionString'] + '.' + infos['CFBundleVersion']
if not re.fullmatch(r'\d+\.\d+\.\d+\.\d+', v):
    raise ValueError('Version du paquet illisible.')
version.write_text(f'#define TRIP_VERSION {v.replace(".", ",")}\n#define TRIP_VERSION_TEXTE "{v}"\n', encoding='ascii')
for nom in noms:
    fichier = source / nom
    if not fichier.is_file() or fichier.stat().st_size == 0:
        raise ValueError(f'Ressource absente ou vide : {nom}')
    if nom in empreintes and sha256(fichier.read_bytes()).hexdigest() != empreintes[nom]:
        raise ValueError(f'Ressource différente du catalogue FERRO · {nom}')
    if nom.endswith('.rgba') and fichier.stat().st_size != 512*512*4:
        raise ValueError(f'Masque de matière incomplet : {nom}')
    if nom in plans and not cmp(plans[nom], fichier, shallow=False):
        raise ValueError(f'Plan différent des sources : {nom}')
    if nom.endswith('.png'):
        taille = 2048 if nom in plans and nom != 'Plans/Sourcils.png' else 512
        with fichier.open('rb') as f:
            if f.read(24)[16:24] != taille.to_bytes(4, 'big') * 2:
                raise ValueError(f'Texture de dimensions incorrectes : {nom}')
    destination = sortie / nom
    destination.parent.mkdir(exist_ok=True, parents=True)
    shutil.copyfile(fichier, destination)
print(f'Mindball {v}, {len(noms)} ressources communes importées.')
