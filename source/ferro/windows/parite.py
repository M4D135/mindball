#!/usr/bin/env python3
"""Captures hors écran de Mindball et contrôle strict des pixels décodés."""
import argparse
import json
import os
import re
import struct
import subprocess
import sys
from pathlib import Path

# Les onze lieux, l'ouverture, les transitions, la vitre et le HUD. Les 19
# rencontres et le butin sont dessinés par leurs propres programmes.
PLANS = tuple(f'{moment}+s{i}' for i in range(5)
              for moment in ('sortie:0.09', 'sortie:0.32', 'sortie:0.56',
                             'sortie:0.14+confort', 'matin:0.24', 'matin:0.85'))
BONUS = tuple(f'prisme:3+v1+l{i}' for i in range(16))
RETOURS = tuple(f'enfer:{moment}+v{i}' for i in (0, 1)
                for moment in ('envol:0.94', 'retour:0.02', 'retour:0.32'))
POSES = (
    'sortie:0.22', 'sortie:0.73', 'astral', 'prisme:3.35+v1+h60',
    *(f'{genre}:4+v{i}' for genre, n in [('prisme', 4), ('dub', 4), ('enfer', 3)]
      for i in range(n)),
    'prisme:3+confort', 'dub:2>3@0.6', 'enfer:rate:0.3', 'penombre',
    'prisme:envol:0.5', 'dub:retour:0.3', 'fin:0.8', 'prisme:3+b', 'dub:3+c1.2',
    *(f'prisme:4+g{i}@4' for i in range(19)),
    *PLANS, *BONUS, *RETOURS,
    'enfer:4+chose0.5', 'enfer:4+c0.95+nu', 'dub:3+charmes0.5',
    'matin:0.9+s4+n8_3', 'dub:pose:0.4+dprisme+w2+v1',
)


def serie(jeu, sortie, poses, largeur, hauteur, avance):
    exe = jeu.resolve(strict=True)
    if exe.is_dir():
        exe = exe / 'Contents/MacOS' / exe.stem
    # Les anciens résultats ne doivent jamais combler un trou de cette série.
    dossier = sortie.resolve()
    dossier.mkdir(parents=True, exist_ok=False)
    env = {k: v for k, v in os.environ.items() if not k.startswith(('TRIP_', 'RICOCHEY_'))}
    env.update(TRIP_LANGUE='fr', TRIP_SECTION='3', TRIP_POSES_AVANCE=str(avance), TRIP_PLEINE='1')
    subprocess.run([exe, '--poses', dossier, ','.join(poses), str(largeur), str(hauteur)],
                   check=True, env=env)
    attendus = {f'{i:02}-{re.sub("[^A-Za-z0-9]", "-", p)}.png' for i, p in enumerate(poses)}
    fournis = {p.name for p in dossier.glob('*.png')}
    if attendus != fournis:
        raise ValueError(f'Captures absentes ou inattendues : {sorted(attendus ^ fournis)}')
    # Le contrôle de taille ne doit pas nécessiter Pillow sur les hôtes du jeu.
    for nom in sorted(fournis):
        with (dossier / nom).open('rb') as image:
            entete = image.read(24)
        if len(entete) != 24 or entete[:16] != b'\x89PNG\r\n\x1a\n\x00\x00\x00\rIHDR':
            raise ValueError(f'En-tête PNG absent ou tronqué dans {nom}')
        w, h = struct.unpack_from('>II', entete, 16)
        if (w, h) != (largeur, hauteur):
            raise ValueError(f'{nom} mesure {w} × {h}, attendu {largeur} × {hauteur}')
    print(f'{len(attendus)} captures dans {dossier}')
    return 0


def capturer(args):
    return serie(args.jeu, args.sortie, POSES, args.largeur, args.hauteur, 110)


def ordre(args):
    # Le panneau de fin ne doit ni animer les effets figés ni changer
    # l'atterrissage suivant selon le temps réel de rendu du GPU.
    arrivee = 'dub:pose:0.4+dprisme+w2+v1'
    serie(args.jeu, args.sortie, (arrivee, 'matin:0.9+s4+n8_3', arrivee), 1280, 720, 110)
    avant, _, apres = sorted(args.sortie.glob('*.png'))
    if avant.read_bytes() != apres.read_bytes():
        raise ValueError('Le panneau de fin modifie la pose suivante.')
    print('Arrivée Dub identique avant et après le panneau de fin.')
    return 0


FORMATS = ((500, 400), (700, 1000), (1501, 733), (1710, 1107), (1107, 1710))


def formats(args):
    # La passe à demi-définition lit la profondeur de la passe pleine.
    # Tester aussi une seule dimension impaire, en paysage puis en portrait.
    args.sortie.mkdir(parents=True, exist_ok=False)
    for i, (w, h) in enumerate(FORMATS, 1):
        print(f'Format {i}/{len(FORMATS)}  {w}x{h}', file=sys.stderr, flush=True)
        serie(args.jeu, args.sortie / f'{w}x{h}', ('enfer:3+v2', 'enfer:3+v2+l13'), w, h, 12)
    return 0


def comparer(a, b):
    # Comparaison de tous les pixels, sans recadrage, redimensionnement, seuil
    # ou compression. Les deux moteurs exportent du RVB opaque.
    from PIL import Image, ImageChops
    with Image.open(a) as gauche, Image.open(b) as droite:
        if gauche.format != 'PNG' or droite.format != 'PNG':
            raise ValueError('Un fichier ne contient pas une capture PNG.')
        if gauche.size != droite.size:
            return dict(erreur='dimensions', mac=gauche.size, windows=droite.size)
        if gauche.mode not in ('RGB', 'RGBA') or droite.mode not in ('RGB', 'RGBA'):
            raise ValueError('Une capture de Mindball doit être en RVB ou RVBA.')
        diff = ImageChops.difference(gauche.convert('RGBA'), droite.convert('RGBA'))
        r, g, b, alpha = diff.split()
        maxi = ImageChops.lighter(ImageChops.lighter(r, g), ImageChops.lighter(b, alpha))
        n = gauche.width * gauche.height
        return dict(dimensions=gauche.size, pixels=n, differents=n-maxi.histogram()[0],
                    ecart_max=maxi.getextrema()[1], rectangle=maxi.getbbox())


def mesurer(args):
    noms_mac = {p.name for p in args.mac.glob('*.png')}
    noms_win = {p.name for p in args.windows.glob('*.png')}
    if not noms_mac or not noms_win:
        raise ValueError('Chaque dossier doit contenir au moins une capture PNG.')
    if noms_mac != noms_win:
        raise ValueError(f'Séries différentes : {sorted(noms_mac ^ noms_win)}')
    rapport = {}
    for nom in sorted(noms_mac):
        rapport[nom] = comparer(args.mac / nom, args.windows / nom)
    print(json.dumps(rapport, indent=2, ensure_ascii=False))
    return int(any('erreur' in v or v['differents'] for v in rapport.values()))


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    commandes = p.add_subparsers(required=True)
    c = commandes.add_parser('capturer', help='Créer les poses dans un nouveau dossier.')
    c.add_argument('jeu', type=Path, help='Mindball.app ou Mindball.exe')
    c.add_argument('sortie', type=Path)
    c.add_argument('--largeur', type=int, default=1280)
    c.add_argument('--hauteur', type=int, default=720)
    c.set_defaults(executer=capturer)
    o = commandes.add_parser('ordre', help="Vérifier que la fin ne modifie pas la pose suivante.")
    o.add_argument('jeu', type=Path)
    o.add_argument('sortie', type=Path)
    o.set_defaults(executer=ordre)
    f = commandes.add_parser('formats', help=f'Contrôler le cadre et la profondeur sur {len(FORMATS)} formats.')
    f.add_argument('jeu', type=Path, help='Mindball.app ou Mindball.exe')
    f.add_argument('sortie', type=Path)
    f.set_defaults(executer=formats)
    m = commandes.add_parser('comparer', help='Requiert Pillow. Retourne 1 au premier écart de pixels.')
    m.add_argument('mac', type=Path)
    m.add_argument('windows', type=Path)
    m.set_defaults(executer=mesurer)
    a = p.parse_args()
    try:
        raise SystemExit(a.executer(a))
    except (OSError, ValueError, ImportError, subprocess.CalledProcessError) as e:
        p.error(str(e))
