"""Inventaire commun aux deux hôtes et préparation des plans du paquet Mac."""
from pathlib import Path

ferro = Path(__file__).resolve().parents[1]
catalogue = ferro.parents[1] / 'ferro-rust/ressources/catalogue.tsv'
empreintes = {}
for ligne in catalogue.read_text(encoding='utf-8').splitlines():
    mode, source, original, nom, empreinte = ligne.split('\t')
    if mode in ('hdr', 'orme', 'png512', 'glb'):
        if nom in empreintes or '..' in Path(nom).parts or Path(nom).is_absolute():
            raise ValueError(f'Nom de ressource invalide · {nom}')
        empreintes[nom] = empreinte
if len(empreintes) != 73:
    raise ValueError('Catalogue FERRO incomplet')
noms = [*empreintes, 'Pont-R01.jpg', 'MENTIONS.txt']

# Les 75 ressources de base ont leur propre preuve d'origine. Les plans
# Blender sont versionnés avec le jeu, y compris quand la CI part de ce socle.
historiques = tuple(noms)
plans = {'Plans/ORIGINES.md': ferro / 'essai/trip/plateau/ORIGINES.md'}
for nom in ('Cameras.bin', 'Proche.pose', 'Sourcils.png'):
    plans['Plans/' + nom] = ferro / 'ressources/Plans' / nom
for lot in ('Proche', 'Fond', 'Foret', 'Plage', 'Cercle', 'Bains'):
    for ext in ('.sommets', '.classes', '-relief.png', '-eclaire.png', '-matin.png'):
        plans['Plans/' + lot + ext] = ferro / 'ressources/Plans' / (lot + ext)
    if lot != 'Proche':
        for carte in ('Details.png', 'Distance.mm16', 'Details-matin.png', 'Distance-matin.mm16'):
            nom = carte if lot == 'Fond' else lot + '-' + carte
            plans['Plans/' + nom] = ferro / 'ressources/Plans' / nom
noms.extend(plans)


def verifier_plans():
    """Refuser une cuisson incomplète, même si un ancien paquet était complet."""
    for nom, f in plans.items():
        if f.is_symlink() or not f.is_file() or not f.stat().st_size:
            raise ValueError(f'Plan absent ou vide : {nom}')
        n = f.stat().st_size
        if f.suffix == '.png':
            cote = 512 if f.name == 'Sourcils.png' else 2048
            with f.open('rb') as flux:
                if flux.read(24) != b'\x89PNG\r\n\x1a\n\0\0\0\rIHDR' + cote.to_bytes(4, 'big') * 2:
                    raise ValueError(f'Texture du plan incorrecte : {nom}')
        elif f.suffix == '.sommets':
            if n % 96 or n > 32 * 2_000_000 or f.with_suffix('.classes').stat().st_size != n // 96:
                raise ValueError(f'Maillage et classes incompatibles : {nom}')
        elif f.suffix == '.pose':
            if n * 2 != f.with_suffix('.sommets').stat().st_size:
                raise ValueError(f'Pose et maillage incompatibles : {nom}')
        elif (f.suffix == '.mm16' and n != 2048**2 * 2) or (f.suffix == '.bin' and n != 240):
            raise ValueError(f'Longueur de plan incorrecte : {nom}')


if __name__ == '__main__':
    import argparse
    from shutil import copyfile
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--ressources', type=Path)
    args = cli.parse_args()
    verifier_plans()
    if args.ressources:
        dossier = args.ressources / 'Plans'
        if dossier.is_symlink():
            raise ValueError(f'Dossier de plans lié : {dossier}')
        dossier.mkdir(parents=True, exist_ok=True)
        for nom, f in plans.items():
            dest = args.ressources / nom
            if dest.is_symlink():
                raise ValueError(f'Destination liée : {nom}')
            copyfile(f, dest)
    print(f'{len(plans)} ressources des plans vérifiées.')
