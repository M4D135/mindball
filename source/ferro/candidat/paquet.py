"""Construire un ZIP local vérifiable du seul client Voyage C1 de ce commit."""
import argparse
import hashlib
from pathlib import Path
import plistlib
import shutil
import subprocess
import sys
import tempfile
import zipfile


def fichiers(racine):
    return {f.relative_to(racine): hashlib.sha256(f.read_bytes()).hexdigest()
            for f in racine.rglob('*') if f.is_file()}


def verifier_mac(app):
    info = plistlib.loads((app / 'Contents/Info.plist').read_bytes())
    if (info['CFBundleIdentifier'], info['CFBundleShortVersionString'], info['CFBundleVersion']) != (
            'fr.estrasse.ricochey.voyage.c1', '0.1.9', '54'):
        raise ValueError('Application incompatible avec Voyage C1')
    subprocess.run(['codesign', '--verify', '--strict', '--deep', app], check=True)
    subprocess.run(['lipo', '-verify_arch', 'arm64', app / 'Contents/MacOS/Ricochey'], check=True)


def paquet(source, sortie, fluidite_windows=False):
    mac = sys.platform == 'darwin'
    if not mac and sys.platform != 'win32':
        raise ValueError('Utiliser le système de destination')
    ici = Path(__file__).resolve().parent
    sha = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ici, text=True).strip()
    plateforme = 'macOS-arm64' if mac else 'Windows-x64'
    nom = f'Ricochey-Voyage-C1-{plateforme}-{sha[:12]}'
    sortie.mkdir(parents=True, exist_ok=True)
    archive = sortie / (nom + '.zip')
    if archive.exists():
        raise FileExistsError(archive)
    with tempfile.TemporaryDirectory() as temporaire:
        dossier = Path(temporaire) / nom
        dossier.mkdir()
        if mac:
            app = dossier / 'Ricochey Voyage C1.app'
            subprocess.run(['ditto', source / 'Ricochey.app', app], check=True)
            verifier_mac(app)
            consigne = ('Mac Apple Silicon, macOS 15 ou ultérieur. Ouvrir ici Ricochey Voyage C1.app.\n'
                        'Signature locale ad hoc. Aucun Developer ID ni notarisation. Respecter les alertes macOS.\n'
                        'Choisir Voyage et valider avec Entrée. D change le format de la fenêtre.\n'
                        'Après la défaite, utiliser la commande de reprise à l’écran.\n'
                        'Profil temporaire dans $TMPDIR/Ricochey-Voyage-C1.')
        else:
            exe = source / 'Ricochey.exe'
            if 'Ricochey-Voyage-C1'.encode('utf-16le') not in exe.read_bytes():
                raise ValueError('Le client ne contient pas le profil isolé C1')
            shutil.copyfile(exe, dossier / exe.name)
            ressources = dossier / 'Ressources'
            shutil.copytree(source / 'Ressources', ressources)
            for fichier in ['Jeu.hlsl', 'Pont-R01.jpg', 'Neons.rgba16f']:
                if not (ressources / fichier).stat().st_size:
                    raise ValueError(fichier)
            shutil.copyfile(ici / 'Controle-PC.txt', dossier / 'Controle-PC.txt')
            consigne = ('Windows x64. Garder le dossier Ressources à côté de Ricochey.exe et lancer cet exécutable.\n'
                        'Redimensionner la fenêtre pour changer son orientation. D au titre lance la Démo.\n'
                        'Les mises à jour Windows se font par extraction du ZIP dans un nouveau dossier.\n'
                        '1 ouvre Voyage. R reprend au dernier sas et T ramène au titre. Voir Controle-PC.txt.\n'
                        'Profil temporaire dans %TEMP%\\Ricochey-Voyage-C1.')
            if fluidite_windows:
                shutil.copyfile(ici.parent / 'tests/lire_gel.py', dossier / 'lire_gel.py')
                consigne += (
                    '\nPour observer un blocage, fermer d’abord le jeu et lancer Ricochey.exe --diagnostic-gel.'
                    '\nLe journal facultatif reste dans %TEMP%\\Ricochey-Voyage-C1\\Gel-C1.csv. Renommer ce fichier'
                    '\navant un autre diagnostic. Un lancement ordinaire ne crée ni ne remplace le journal.')
                consigne += (
                    '\nInterface Liquid Glass. C stabilise le fond des instruments et réduit les reflets. Pendant « Sauvegarde en cours… », la fenêtre reste disponible et le vol attend le disque.'
                    '\nR ou T est retenu une seule fois. Fermer demande une sortie après écriture.'
                    '\nEn cas d’erreur, R ou A réessaie. Fermer alors conserve le dernier point validé.'
                    '\nLes 40 textures sont préparées avant le lancement. Le mode normal garde la file graphique habituelle.'
                    '\nEssai facultatif en rendu logiciel uniquement avec Ricochey.exe --warp. La limite d’une image'
                    '\nréduit les attentes longues en vol sur nos machines virtuelles, avec des changements de format'
                    '\nparfois plus lents. La reprise après T réutilise les shaders dans le même processus. Le gel prolongé reste à reproduire. Relancer sans argument pour revenir au mode normal.')
        contenu = f"""Ricochey · Voyage C1 · {plateforme}
Version {"0.1.9, build 54" if mac else "0.1.11, build 56"} · candidat de test privé
Commit {sha}

Extraire tout le dossier dans un emplacement neuf. Ne remplacer aucune installation.
{consigne}
La reprise C1 est indépendante du jeu installé et peut disparaître au nettoyage des fichiers temporaires.

Viser à la souris. Espace sert et avance. Le premier virage est en section 2 du Voyage normal.
La caméra accompagne la courbe et garde son axe aux portes. À zéro vie, reprendre au dernier sas.
Si une caisse bloque le service, déplacer la raquette pour libérer la bille.
Dans Effacement 6, briser les cibles restantes pour rouvrir le sas. Le cockpit indique leur nombre.
La Démo du titre suit Infini. Le pilote automatique de Voyage est réservé aux essais.
Les commandes du joueur et les conditions de passage restent identiques.

Contrôles prévus pour ce lot
• Démarrage, Voyage, perte, reprise V3 et retour au titre sur profil de test.
• Caméra, caisse en section 38, Démo, collecte et formats de fenêtre.
• Écran réel, manette et écoute restent à vérifier. Les essais hors écran ne mesurent pas la cadence affichée.
"""
        (dossier / 'README.txt').write_text(contenu, encoding='utf-8-sig')
        essai = Path(temporaire) / 'verification'
        essai.mkdir()
        if mac:
            subprocess.run(['ditto', '-c', '-k', '--sequesterRsrc', '--keepParent', dossier, archive], check=True)
            subprocess.run(['ditto', '-x', '-k', archive, essai], check=True)
            verifier_mac(essai / nom / app.name)
        else:
            with zipfile.ZipFile(archive, 'x', zipfile.ZIP_DEFLATED) as z:
                for f in sorted(dossier.rglob('*')):
                    if f.is_file():
                        z.write(f, f.relative_to(dossier.parent))
            with zipfile.ZipFile(archive) as z:
                z.extractall(essai)
        attendu = fichiers(dossier)
        if fichiers(essai / nom) != attendu:
            raise ValueError('Contenu du ZIP différent après extraction')
        print(len(attendu), 'fichiers vérifiés après extraction')
        print(hashlib.sha256(archive.read_bytes()).hexdigest(), archive.name)


if __name__ == '__main__':
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument('source', type=Path)
    args.add_argument('sortie', type=Path)
    args.add_argument('--fluidite-windows', action='store_true', help="Documenter les deux options du candidat WARP")
    choix = args.parse_args()
    paquet(choix.source.resolve(), choix.sortie.resolve(), choix.fluidite_windows)
