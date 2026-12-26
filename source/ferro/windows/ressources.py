"""Importer uniquement les ressources d'exécution de Trip depuis le même paquet Mac."""
import plistlib
import re
import shutil
import sys
from pathlib import Path

app, sortie, version = map(Path, sys.argv[1:])
contenu = app / 'Contents'
source = contenu / 'Resources'
ferro = Path(__file__).resolve().parents[1]
with (contenu / 'Info.plist').open('rb') as fichier:
    infos = plistlib.load(fichier)
if infos['CFBundleIdentifier'] != 'fr.estrasse.ricochey.trip':
    raise ValueError('Ce paquet ne correspond pas à Trip.')
v = infos['CFBundleShortVersionString'] + '.' + infos['CFBundleVersion']
if not re.fullmatch(r'\d+\.\d+\.\d+\.\d+', v):
    raise ValueError('Version du paquet illisible.')
version.write_text(f'#define TRIP_VERSION {v.replace(".", ",")}\n#define TRIP_VERSION_TEXTE "{v}"\n', encoding='ascii')
noms = ['Neons.rgba16f', 'Pont-R01.jpg', 'MENTIONS.txt']
for png in sorted((ferro / 'heritage/ressources/Surfaces').rglob('*.png')):
    noms.append('Surfaces/' + (png.with_suffix('.rgba').name if png.stem.endswith('_ORME') else png.name))
for glb in sorted((ferro / 'heritage/ressources/Maillages').glob('SM_Ricochey*.glb')):
    noms.append('Maillages/' + glb.stem[len('SM_Ricochey'):] + '.sommets')
for nom in noms:
    fichier = source / nom
    if not fichier.is_file() or fichier.stat().st_size == 0:
        raise ValueError(f'Ressource absente ou vide : {nom}')
    if nom.endswith('.rgba') and fichier.stat().st_size != 512*512*4:
        raise ValueError(f'Masque de matière incomplet : {nom}')
    if nom.endswith('.png') and fichier.read_bytes()[16:24] != b'\x00\x00\x02\x00' * 2:
        raise ValueError(f'Texture de dimensions incorrectes : {nom}')
    destination = sortie / nom
    destination.parent.mkdir(exist_ok=True, parents=True)
    shutil.copyfile(fichier, destination)
print(f'Trip {v}, {len(noms)} ressources communes importées.')
