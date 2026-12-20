"""Reprendre un même point de Voyage avec les deux ZIP dans la VM de livraison."""
import ctypes as c
from ctypes import wintypes as t
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tests"))
from lire_gel import lire


def exiger(valide, message):
    if not valide:
        raise RuntimeError(message)


def ouvrir(exe, version, temporaire):
    ui = c.WinDLL("user32")
    ui.FindWindowW.argtypes = [t.LPCWSTR, t.LPCWSTR]
    ui.FindWindowW.restype = t.HWND
    ui.GetWindowThreadProcessId.argtypes = [t.HWND, c.POINTER(t.DWORD)]
    ui.GetWindowThreadProcessId.restype = t.DWORD
    ui.GetWindowTextW.argtypes = [t.HWND, t.LPWSTR, c.c_int]
    ui.GetWindowTextW.restype = c.c_int
    ui.PostMessageW.argtypes = [t.HWND, t.UINT, t.WPARAM, t.LPARAM]
    ui.PostMessageW.restype = t.BOOL
    temporaire.mkdir()
    trace = temporaire / "Ricochey-Voyage-C1" / "Gel-C1.csv"
    env = dict(os.environ, TEMP=str(temporaire), TMP=str(temporaire))
    demarrage = subprocess.STARTUPINFO()
    demarrage.dwFlags = subprocess.STARTF_USESHOWWINDOW
    demarrage.wShowWindow = 4  # SW_SHOWNOACTIVATE
    proc = subprocess.Popen([str(exe), "--diagnostic-gel", "--warp"], cwd=temporaire,
                            env=env, startupinfo=demarrage)

    def attendre(etat, condition):
        limite = time.monotonic() + 45
        while time.monotonic() < limite:
            exiger(proc.poll() is None, f"Sortie inattendue {proc.returncode}")
            if trace.exists() and trace.stat().st_size >= 512:
                observations = lire(trace)
                if observations and observations[-1]["etat"] == etat and condition(observations[-1]):
                    print(observations[-1], flush=True)
                    return observations[-1]
            time.sleep(.05)
        raise TimeoutError(etat)

    def verifier_fenetre():
        pid = t.DWORD()
        exiger(proc.poll() is None and ui.GetWindowThreadProcessId(fenetre, c.byref(pid))
               and pid.value == proc.pid, "Mauvais processus ou fenêtre fermée")

    def ordre(n):
        verifier_fenetre()
        exiger(ui.PostMessageW(fenetre, 0x111 if n else 0x10, n, 0), "Commande refusée")

    def titre():
        verifier_fenetre()
        buf = c.create_unicode_buffer(1024)
        exiger(ui.GetWindowTextW(fenetre, buf, len(buf)), "Titre absent")
        return buf.value

    try:
        attendre("menu", lambda ligne: ligne["phase"] == "repos")
        fenetre = ui.FindWindowW("RicocheyFerro", None)
        exiger(version in titre(), "Version incorrecte au pont")
        ordre(102)  # Voyage, reprendre le V3
        ordre(104)  # Pause avant le premier renvoi
        pause = attendre("pause", lambda ligne: ligne["presentations"] >= 4 and "PAUSE" in titre())
        vue = titre()
        print(vue, flush=True)
        for attendu in (version, "Voyage", "Section 2/160", "Score FERRO 2 214", "Vies 5", "WARP"):
            exiger(attendu in vue, f"Champ manquant en reprise : {attendu}")
        ordre(104)
        vol = attendre("vol", lambda ligne: ligne["pas"] >= pause["pas"] + 5)
        ordre(110)
        attendre("menu", lambda ligne: ligne["phase"] == "repos" and ligne["pompes"] > vol["pompes"])
        ordre(0)
        exiger(proc.wait(timeout=15) == 0 and lire(trace)[-1]["phase"] == "sortie", "Sortie incorrecte")
        shutil.copyfile(trace, Path("build") / (temporaire.name + ".csv"))
    finally:
        if proc.poll() is None:
            proc.terminate()
            proc.wait(timeout=10)


def main():
    exiger(os.environ.get("GITHUB_ACTIONS") == "true" and os.environ.get("RUNNER_OS") == "Windows"
           and os.environ.get("RICOCHEY_ENVIRONNEMENT") == "github-hosted", "Réservé à la VM éphémère")
    # Octets exportés par ProfilVirageVoyage, fichier avant.sauve de la CI Windows 50677632792.
    (ancien,) = Path("avant55").glob("ProfilVirageVoyage-*/avant.sauve")
    donnees = ancien.read_bytes()
    digest = hashlib.sha256(donnees).hexdigest()
    exiger(digest == "1be95ddfeb2e954c3d683162d59588e765be0339d536363715a673a214c68864", "Ancien V3 inattendu")
    dossier = Path(os.environ["LOCALAPPDATA"]) / "Estrasse" / "Ricochey FERRO"
    reserve = dossier.with_name("Profil de migration 55 vers 56")
    exiger(not dossier.exists() and not reserve.exists(), "VM déjà utilisée")
    dossier.mkdir(parents=True)
    point = dossier / "Voyage-Prisme-Loot3.sauve"
    with point.open("xb") as f:
        f.write(donnees)
    for repertoire, version, numero in [("extrait55", "0.1.10 (55)", "55"), ("extrait", "0.1.11 (56)", "56")]:
        exe = Path(repertoire, "Ricochey.exe").resolve(strict=True)
        print(version, hashlib.sha256(exe.read_bytes()).hexdigest(), flush=True)
        ouvrir(exe, version, Path("migration" + numero).resolve())
        exiger(list(dossier.glob("*.sauve")) == [point] and point.read_bytes() == donnees, "V3 modifié")
        shutil.copyfile(point, Path("build") / ("point" + numero + ".sauve"))
    # Réserver le chemin normal au test séparé de premier lancement sans sauvegarde.
    dossier.rename(reserve)
    print("PASS migration Windows V3 S2, 214 points et 5 vies, mêmes octets", digest)


if __name__ == "__main__":
    main()
