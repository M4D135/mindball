"""Recette explicite du seul candidat Virages local. Aucun lancement par défaut."""
import argparse
import hashlib
import math
import os
import plistlib
import re
import statistics
import subprocess
import time
from pathlib import Path


# Quatre paires. A et B apparaissent deux fois en tête de paire,
# à des rangs de même moyenne sur toute la série.
ORDRE = ("A1", "B1", "B2", "A2", "B3", "A3", "A4", "B4")


def verifier_repos(pid=None):
    systeme = plistlib.loads(subprocess.check_output(["ioreg", "-n", "Root", "-d1", "-a"]))
    sessions = [s for s in systeme.get("IOConsoleUsers", []) if s.get("kCGSSessionOnConsoleKey")]
    if systeme.get("IOConsoleLocked") is not False or len(sessions) != 1 or sessions[0].get("CGSSessionScreenIsLocked"):
        raise RuntimeError("Mac verrouillé ou session non vérifiable")
    parties = subprocess.run(["pgrep", "-x", "Ricochey"], stdout=subprocess.PIPE, text=True)
    if parties.returncode not in (0, 1) or any(int(p) != pid for p in parties.stdout.split()):
        raise RuntimeError("Partie concurrente ou état inconnu")
    entree = subprocess.check_output(["ioreg", "-c", "IOHIDSystem", "-r", "-d", "1"])
    repos = re.search(rb'"HIDIdleTime" = (\d+)', entree)
    if not repos or int(repos[1]) < 15000000000:
        raise RuntimeError("Activité clavier ou souris, ou inactivité non vérifiable")


def bilan(lignes, cache):
    donnees = [l.split() for l in lignes if l.startswith("PRESENTATION ")]
    etat = [l for l in lignes if l.startswith("METAL ")]
    traces = [l for l in lignes if l.startswith("TRACE ")]
    if (len(donnees) != 1013 or len(etat) != 1 or len(traces) != 2018
            or not any(l.startswith("PASS 521 + 1497 pas") for l in lignes)
            or not any(l.startswith("PASS menu") for l in lignes)):
        raise ValueError("Parcours ou notifications incomplets")
    config = dict(v.split("=") for v in etat[0].split()[1:])
    if int(config["cache"]) != cache or min(int(config[k]) for k in ("largeur", "hauteur")) <= 0:
        raise ValueError("Condition non conforme")
    amorces = [l.split() for l in lignes if l.startswith("AMORCE ")]
    if not amorces:
        raise ValueError("Amorce Metal absente")
    for n, (_, numero, avant, apres) in enumerate(amorces, 1):
        a, b = float(avant), float(apres)
        if (int(numero) != n or not math.isfinite(a) or not math.isfinite(b) or a <= 0
                or (n < len(amorces) and b != 0) or (n == len(amorces) and not a <= b <= float(donnees[0][3]))):
            raise ValueError(f"Amorce Metal invalide {n}")
    precedents = []
    for i, (_, index, pas, debut, fin) in enumerate(donnees):
        # i=0,1 pont. Vol 1..1010 aux indices 2..1011. i=1012 retour.
        attendu = 0 if i in (0, 1, 1012) else 1 if i in (262, 1011) else 2
        t, v = float(debut), float(fin)
        if (int(index) != i or int(pas) != attendu or not math.isfinite(t) or not math.isfinite(v)
                or not 0 < t <= v or (precedents and v <= precedents[-1])):
            raise ValueError(f"Présentation invalide {i}")
        precedents.append(v)
    intervalles = [(precedents[i] - precedents[i-1]) * 1000 for i in range(2, 1012)]
    print(etat[0], "entrée / reprise en ms", round(intervalles[0], 3), round(intervalles[261], 3))
    print("Délai du début de traitement à la présentation en ms",
          [round(1000*(precedents[i]-float(donnees[i][3])), 3) for i in (2, 263)])
    return traces, (config["largeur"], config["hauteur"]), intervalles


def resumer(durees):
    ordre = sorted(durees)
    print(len(ordre), "intervalles en ms, médiane / p95 / p99 / max",
          *(round(x, 3) for x in (statistics.median(ordre), ordre[math.ceil(.95*len(ordre))-1],
                                  ordre[math.ceil(.99*len(ordre))-1], ordre[-1])),
          "au-dessus de 1/60 s", sum(t > 1000/60 for t in ordre))


def passage(exe, chemin, cache):
    env = {k: v for k, v in os.environ.items() if not k.startswith("RICOCHEY_")}
    env.update(RICOCHEY_QA_MENU_VIRAGES="1", RICOCHEY_QA_CADENCE="1", RICOCHEY_QA_PRESENTATIONS_VIRAGES="oui")
    if not cache:
        env["RICOCHEY_QA_SANS_CACHE"] = "1"
    verifier_repos()
    with chemin.open("xb") as out:
        debut = time.monotonic()
        p = subprocess.Popen([str(exe), "--essai"], env=env, stdout=out, stderr=subprocess.STDOUT)
        try:
            while p.poll() is None:
                verifier_repos(p.pid)
                if time.monotonic() - debut > 65:
                    raise TimeoutError("Délai de présentation")
                time.sleep(.5)
            if p.returncode:
                raise RuntimeError(f"Échec {chemin} code {p.returncode}")
        finally:
            if p.poll() is None:
                p.terminate()
                try:
                    p.wait(3)
                except subprocess.TimeoutExpired:
                    p.kill()
                    p.wait()


def principal():
    parser = argparse.ArgumentParser(description=__doc__)
    choix = parser.add_mutually_exclusive_group(required=True)
    choix.add_argument("--etat", action="store_true")
    choix.add_argument("--lancer", type=Path, metavar="CANDIDAT.app")
    choix.add_argument("--relire", action="store_true")
    parser.add_argument("--dossier", type=Path)
    args = parser.parse_args()
    if args.etat:
        verifier_repos()
        print("Mac déverrouillé et inactif, aucune partie détectée")
        return
    if args.dossier is None:
        parser.error("--dossier requis")
    if args.lancer:
        contenu = args.lancer.resolve() / "Contents"
        info = plistlib.loads((contenu / "Info.plist").read_bytes())
        exe = contenu / "MacOS/Ricochey"
        binaire = exe.read_bytes()
        if (info.get("CFBundleIdentifier") != "fr.estrasse.ricochey.virages.local"
                or b"RICOCHEY_QA_PRESENTATIONS_VIRAGES" not in binaire or b"AMORCE %u" not in binaire):
            raise ValueError("Candidat local instrumenté requis")
        subprocess.run(["codesign", "--verify", "--deep", "--strict", str(args.lancer)], check=True)
        args.dossier.mkdir()
        print("Laisser le bureau libre. Vérification dans 20 secondes.", flush=True)
        time.sleep(20)
        (args.dossier / "binaire.sha256").write_text(hashlib.sha256(binaire).hexdigest() + "\n")
    reference = None
    total = {0: [], 1: []}
    ordre = args.dossier / "ordre.txt"
    if not args.lancer and ordre.read_text().splitlines() != list(ORDRE):
        raise ValueError("Ordre des passages incomplet ou non équilibré")
    fin = 0.
    for nom in ORDRE:
        cache = int(nom.startswith("B"))
        fichier = args.dossier / (nom + ".log")
        if args.lancer:
            passage(exe, fichier, cache)
        lignes = fichier.read_text().splitlines()
        traces, taille, ms = bilan(lignes, cache)
        temps = [float(l.split()[4]) for l in lignes if l.startswith("PRESENTATION ")]
        if temps[0] <= fin:
            raise ValueError("Passages inversés ou superposés")
        fin = temps[-1]
        if reference is None:
            reference = (traces, taille)
        if (traces, taille) != reference:
            raise ValueError("Traces ou résolution différentes")
        if args.lancer:
            with ordre.open("a", encoding="ascii") as journal:
                journal.write(nom + "\n")
        print(nom, end=" ")
        resumer(ms)
        total[cache].extend(ms)
    for cache, valeurs in total.items():
        print("B" if cache else "A", end=" ")
        resumer(valeurs)


if __name__ == "__main__":
    try:
        principal()
    except (RuntimeError, ValueError, OSError, subprocess.SubprocessError) as erreur:
        raise SystemExit(str(erreur))
