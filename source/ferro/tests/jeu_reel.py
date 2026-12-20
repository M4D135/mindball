"""Recette en VM sur le seul processus du candidat extrait. Aucun événement global."""
from ctypes import WinDLL, byref, c_wchar_p, POINTER
from ctypes.wintypes import HWND, DWORD, BOOL, UINT, WPARAM, LPARAM
import os
from pathlib import Path
import subprocess
import sys
import time
from lire_gel import lire


def controler(chemin, dossier, direct=False):
    if os.environ.get("GITHUB_ACTIONS") != "true" or os.environ.get("RUNNER_OS") != "Windows":
        raise RuntimeError("Réservé au runner Windows")
    if direct and os.environ.get("RICOCHEY_ENVIRONNEMENT") != "github-hosted":
        raise RuntimeError("Le client direct exige une VM éphémère hébergée par GitHub")
    ui = WinDLL("user32", use_last_error=True)
    ui.FindWindowW.argtypes = [c_wchar_p, c_wchar_p]
    ui.FindWindowW.restype = HWND
    ui.GetWindowThreadProcessId.argtypes = [HWND, POINTER(DWORD)]
    ui.GetWindowThreadProcessId.restype = DWORD
    ui.PostMessageW.argtypes = [HWND, UINT, WPARAM, LPARAM]
    ui.PostMessageW.restype = BOOL
    dossier.mkdir(exist_ok=False)
    profil = dossier / "Ricochey-Voyage-C1"
    trace = profil / "Gel-C1.csv"
    sauvegarde = profil / "Voyage-Prisme-Loot3.sauve"
    if direct:
        destination = Path(os.environ["LOCALAPPDATA"]) / "Estrasse" / "Ricochey FERRO"
        if destination.exists():
            raise RuntimeError("Profil existant, essai annulé")
        sauvegarde = destination / sauvegarde.name
    # TEMP et TMP ne sont remplacés que pour cet enfant.
    env = dict(os.environ, TEMP=str(dossier), TMP=str(dossier))
    demarrage = subprocess.STARTUPINFO()
    demarrage.dwFlags = subprocess.STARTF_USESHOWWINDOW
    demarrage.wShowWindow = 4  # SW_SHOWNOACTIVATE
    proc = subprocess.Popen([str(chemin), "--diagnostic-gel", "--warp"],
                            cwd=dossier, env=env, startupinfo=demarrage)

    def attendre(etat, test):
        limite = time.monotonic() + 24
        while time.monotonic() < limite:
            if proc.poll() is not None:
                raise RuntimeError(f"Sortie inattendue {proc.returncode}")
            if trace.exists() and trace.stat().st_size >= 512:
                lignes = lire(trace)
                if lignes and lignes[-1]["etat"] == etat and test(lignes[-1]):
                    print(etat, lignes[-1], flush=True)
                    return lignes[-1]
            time.sleep(.05)
        raise TimeoutError(etat)

    def ordre(commande):
        pid = DWORD()
        if (proc.poll() is not None or not ui.GetWindowThreadProcessId(f, byref(pid))
                or pid.value != proc.pid):
            raise RuntimeError("Fenêtre du candidat absent ou autre instance")
        if not ui.PostMessageW(f, 0x111 if commande else 0x10, commande, 0):
            raise RuntimeError("Commande de menu non transmise")
    try:
        attendre("menu", lambda x: x["phase"] == "repos")
        f = ui.FindWindowW("RicocheyFerro" if direct else "RicocheyVoyageC1", None)
        ordre(102)  # Voyage
        vol = attendre("vol", lambda x: x["pas"] >= 12 and x["presentations"] >= 4)
        ordre(104)
        pause = attendre("pause", lambda x: x["presentations"] > vol["presentations"])
        stable = attendre("pause", lambda x: x["presentations"] >= pause["presentations"] + 4)
        assert pause["pas"] == stable["pas"] and stable["pompes"] > pause["pompes"]
        ordre(104)
        reprise = attendre("vol", lambda x: x["pas"] > stable["pas"] + 5)
        ordre(110)
        attendre("menu", lambda x: x["phase"] == "repos" and x["pompes"] > reprise["pompes"])
        ordre(0)
        assert proc.wait(timeout=10) == 0
        assert lire(trace)[-1]["phase"] == "sortie"
        assert sauvegarde.is_file() and sauvegarde.stat().st_size > 0
        if direct:
            assert not (profil / sauvegarde.name).exists()
            print("PASS reprise V3 créée sur le chemin standard de la VM")
        print("PASS client extrait, menu, vol, pause, reprise, titre, fermeture")
    finally:
        if proc.poll() is None:
            proc.terminate()
            proc.wait(timeout=10)


if __name__ == "__main__":
    if len(sys.argv) not in (3, 4) or (len(sys.argv) == 4 and sys.argv[3] != "--direct"):
        raise SystemExit("jeu_reel.py EXE DOSSIER [--direct]")
    controler(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), len(sys.argv) == 4)
