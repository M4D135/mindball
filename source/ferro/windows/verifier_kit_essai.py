"""Démarrage graphique du ZIP dans une VM GitHub neuve, sans saisie globale."""
import ctypes as c
from ctypes import wintypes as t
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time
import winreg as reg

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tests"))
from lire_gel import lire


def exiger(ok, msg):
    if not ok:
        raise RuntimeError(msg)


def sha(f):
    return hashlib.sha256(f.read_bytes()).hexdigest()


def ouvrir(exe, dossier, section=0):
    ui = c.WinDLL('user32')
    for nom, resultat, args in (
        ('FindWindowW', t.HWND, [t.LPCWSTR, t.LPCWSTR]),
        ('GetWindowThreadProcessId', t.DWORD, [t.HWND, c.POINTER(t.DWORD)]),
        ('GetWindowTextW', c.c_int, [t.HWND, t.LPWSTR, c.c_int]),
        ('PostMessageW', t.BOOL, [t.HWND, t.UINT, t.WPARAM, t.LPARAM]),
        ('GetMenu', t.HMENU, [t.HWND]),
        ('GetSubMenu', t.HMENU, [t.HMENU, c.c_int]),
        ('GetMenuState', t.UINT, [t.HMENU, t.UINT, t.UINT])):
        fonction = getattr(ui, nom)
        fonction.argtypes, fonction.restype = args, resultat
    trace = dossier/'Gel-C1.csv'
    arguments = [str(exe)]
    if section:
        arguments += ['--warp', '--diagnostic-gel']
    startup = subprocess.STARTUPINFO()
    startup.dwFlags = subprocess.STARTF_USESHOWWINDOW
    startup.wShowWindow = 4  # SW_SHOWNOACTIVATE
    proc = subprocess.Popen(arguments, cwd='build', startupinfo=startup)
    titre_kit = 'Ricochey QA · Profil de test · 0.1.11 (56)'

    def attendre(condition, cause):
        fin = time.monotonic() + 40
        while time.monotonic() < fin:
            exiger(proc.poll() is None, f'Sortie inattendue {proc.returncode}')
            resultat = condition()
            if resultat:
                return resultat
            time.sleep(.05)
        raise TimeoutError(cause)

    def verifier():
        pid = t.DWORD()
        exiger(proc.poll() is None and ui.GetWindowThreadProcessId(fenetre, c.byref(pid))
               and pid.value == proc.pid, 'Fenêtre étrangère')

    def titre():
        verifier()
        buf = c.create_unicode_buffer(1024)
        exiger(ui.GetWindowTextW(fenetre, buf, len(buf)), 'Titre absent')
        return buf.value

    def ordre(n):
        verifier()
        exiger(ui.PostMessageW(fenetre, 0x111 if n else 0x10, n, 0), 'Commande refusée')

    def rapide():
        verifier()
        menu = ui.GetSubMenu(ui.GetMenu(fenetre), 1)
        etat = ui.GetMenuState(menu, 111, 0)
        exiger(menu and etat != 0xffffffff, 'Option de préférence absente')
        return bool(etat & 8)

    def observer(etat, condition):
        def derniere():
            if trace.is_file() and trace.stat().st_size >= 512:
                lignes = lire(trace)
                if lignes and lignes[-1]['etat'] == etat and condition(lignes[-1]):
                    return lignes[-1]
        ligne = attendre(derniere, etat)
        print(etat, ligne, flush=True)
        return ligne

    try:
        fenetre = attendre(lambda: ui.FindWindowW('RicocheyTestAttentes', titre_kit), 'pont')
        exiger(titre() == titre_kit and not rapide(), 'Titre de test ou préférence non isolée')
        ordre(111)  # Croisière rapide locale à la session
        attendre(rapide, 'option temporaire')
        ordre(105)
        ordre(106)
        if section:
            observer('menu', lambda x: x['phase'] == 'repos')
            ordre(102)
            ordre(104)
            pause = observer('pause', lambda x: x['presentations'] >= 4 and 'PAUSE' in titre())
            vue = titre()
            print(vue, flush=True)
            for mot in (titre_kit, 'Voyage', f'Section {section}/160', 'Vies 5', 'WARP'):
                exiger(mot in vue, f'Champ manquant {mot}')
            if section == 2:
                exiger('Score FERRO 2 214' in vue, 'Score du V3')
            ordre(104)
            vol = observer('vol', lambda x: x['pas'] > pause['pas'] + 5)
            ordre(110)
            observer('menu', lambda x: x['phase'] == 'repos' and x['pompes'] > vol['pompes'])
        ordre(0)
        exiger(proc.wait(timeout=15) == 0, 'Fermeture du kit')
        if section:
            exiger(lire(trace)[-1]['phase'] == 'sortie', 'Fin du journal')
            shutil.move(trace, Path('build')/f'isole-{section}.csv')
        print('PASS démarrage sans argument et options en mémoire' if not section
              else f'PASS WARP S{section} pause, reprise, menu, fermeture', flush=True)
    finally:
        if proc.poll() is None:
            proc.terminate()
            proc.wait(timeout=10)


def main():
    exiger(os.environ.get('GITHUB_ACTIONS') == 'true' and os.environ.get('RUNNER_OS') == 'Windows'
           and os.environ.get('RICOCHEY_ENVIRONNEMENT') == 'github-hosted', 'VM éphémère GitHub uniquement')
    exe = Path('extrait/Ricochey-Test.exe').resolve(strict=True)
    print('EXE', sha(exe), flush=True)
    base = Path(os.environ['LOCALAPPDATA'])
    normal = base/'Estrasse'/'Ricochey FERRO'
    kit = base/'Ricochey-Essai-Attentes'
    cle = r'Software\Estrasse\Ricochey FERRO'
    exiger(not os.path.lexists(normal) and not os.path.lexists(kit), 'Dossier déjà présent')
    try:
        with reg.OpenKey(reg.HKEY_CURRENT_USER, cle):
            raise RuntimeError('Registre déjà utilisé')
    except FileNotFoundError:
        pass
    (source,) = Path('build').glob('ProfilVirageVoyage-*/profil')
    point = 'Voyage-Prisme-Loot3.sauve'
    exiger(sha(source/point) == 'bf03471899d1628c3d936242bf3b9472b8d53f83a7682a84048fcc613bddb1bc', 'Source S3')
    exiger(sha(source.parent/'avant.sauve') == '1be95ddfeb2e954c3d683162d59588e765be0339d536363715a673a214c68864', 'Source S2')
    shutil.copytree(source, normal)
    with reg.CreateKeyEx(reg.HKEY_CURRENT_USER, cle, 0, reg.KEY_WRITE) as k:
        reg.SetValueEx(k, 'CroisiereRapide', 0, reg.REG_DWORD, 1)

    def etat():
        with reg.OpenKey(reg.HKEY_CURRENT_USER, cle) as k:
            valeur = reg.QueryValueEx(k, 'CroisiereRapide')
            meta = reg.QueryInfoKey(k)
        return (sorted((f.name, sha(f), f.stat().st_mtime_ns) for f in normal.iterdir()),
                normal.stat().st_mtime_ns, valeur, meta)

    initial = etat()
    exiger(len(initial[0]) == 3, 'Trois fichiers témoins requis')
    print('Témoins fictifs V1 V2 V3 S3 et croisière rapide', initial, flush=True)

    def verifier():
        exiger(etat() == initial, 'Profil de référence fictif modifié')

    def refuser(raison, code, *options):
        p = subprocess.run([str(exe), '--warp', *options], timeout=12, cwd='build')
        exiger(p.returncode == code, f'{raison} code {p.returncode}')
        print('PASS refus', raison, code, flush=True)
        verifier()

    refuser('chemin arbitraire', 2, '--journal', str(normal/point))
    exiger(not kit.exists(), 'Écriture sur commande refusée')
    with kit.open('xb') as f:
        f.write(b'fichier temoin')
    refuser('dossier indisponible', 3)
    exiger(kit.read_bytes() == b'fichier temoin', 'Témoin du dossier modifié')
    kit.rename(base/'Ricochey-Essai-Attentes-inaccessible-VM')
    subprocess.run(['cmd', '/d', '/c', 'mklink', '/J', str(kit), str(normal)], check=True)
    refuser('jonction vers le témoin', 3)
    os.rmdir(kit)  # retire uniquement la jonction créée dans la VM
    verifier()
    ouvrir(exe, kit)
    verifier()
    exiger(kit.is_dir() and not any(kit.iterdir()), 'Ouverture du pont')
    (kit/point).hardlink_to(normal/point)
    refuser('lien physique vers la V3', 3)
    (kit/point).unlink()
    verifier()
    ouvrir(exe, kit, 1)
    verifier()
    exiger((kit/point).read_bytes().startswith(b'RICOCHEY-PRISME-LOOT/3\n2,'), 'Nouvelle V3 absente')
    shutil.move(kit/point, Path('build')/'nouveau.sauve')
    shutil.copyfile(source.parent/'avant.sauve', kit/point)
    ouvrir(exe, kit, 2)
    verifier()
    exiger((kit/point).read_bytes() == (source.parent/'avant.sauve').read_bytes(), 'V3 S2 changée')
    shutil.copyfile(kit/point, Path('build')/'repris.sauve')
    print('Témoins finaux', etat())
    print('PASS isolation du ZIP, démarrage, reprise et refus sans repli')


if __name__ == '__main__':
    main()
