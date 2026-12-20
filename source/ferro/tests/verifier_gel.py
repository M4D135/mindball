"""Contrôle du candidat C1 sur les données artificielles de la CI Windows."""
from pathlib import Path
from statistics import median
import csv
import hashlib
import re
import sys

from lire_gel import CAPACITE, TAILLE, lire, resumer

base = Path(sys.argv[1])


def observations(rep):
    fichier = rep / "Gel-C1.csv"
    lignes = lire(fichier)
    assert 0 < len(lignes) <= CAPACITE
    assert fichier.stat().st_size == (len(lignes) + 1) * TAILLE
    for a, b in zip(lignes, lignes[1:]):
        assert b["seq"] == a["seq"] + 1
        for cle in ["ms", "pompes", "pas", "presentations"]:
            assert a[cle] <= b[cle], (cle, a, b)
    return lignes


interrompu = observations(base / "arret")
assert len(interrompu) == CAPACITE and interrompu[0]["seq"] > 1
for phase in ["pompe", "message", "simulation", "rendu", "resize", "disque", "present"]:
    assert any(o["phase"] == phase and o["age_ms"] >= 120 for o in interrompu), phase
assert interrompu[-1]["phase"] == "present" and interrompu[-1]["age_ms"] >= 300
print("Rotation et fin sans destructeur, dernier appel synthétique en cours", interrompu[-1])
references = {}
resultats = []
for nom in ("A1", "B1", "B2", "A2", "Off"):
    dossier = base / nom
    texte = (dossier / "mesure.log").read_text(encoding="utf-8")
    assert texte.count("vendeur=1414 modele=008C") == 4 and "ECHEC" not in texte
    assert re.findall(r"VOL [RTEF] sas=(\d+) tick=(\d+)", texte) == [
        ("2", "2215"), ("3", "4434"), ("4", "6693"), ("5", "8991")]
    assert "ancien point intact" in texte and "dernier sas relu apres fermeture" in texte
    assert texte.count("repetitions ignorees") == 3
    assert len(re.findall(r"ATTENTE [RTEF] ok=[1-9]\d* autres=0 ", texte)) == 4
    assert re.search(r"REESSAI E ok=[1-9]\d* autres=0 ", texte)
    for f in ["Attente-R.bmp", "Attente-T.bmp", "Attente-Erreur.bmp"] + [
            f"temoin-{c}.sauve" for c in "RTEF"]:
        empreinte = hashlib.sha256((dossier / f).read_bytes()).hexdigest()
        assert empreinte == references.setdefault(f, empreinte), (nom, f)
    pas = re.findall(r"CALCUL_C1 [RTEF] pas=(\d+) total_ms=([\d.]+)", texte)
    assert len(pas) == 4
    nombre = sum(int(n) for n, _ in pas)
    dessins, temps = re.search(r"DESSINS_C1 nombre=(\d+) total_ms=([\d.]+)", texte).groups()
    resultats.append(dict(serie=nom, pas=nombre, us_pas=1000 * sum(float(t) for _, t in pas) / nombre,
                          dessins=int(dessins), ms_dessin=float(temps)/int(dessins)))
    journal = dossier / "Gel-C1.csv"
    if not nom.startswith("B"):
        assert not journal.exists()
        continue
    lignes = observations(dossier)
    resumer(lignes)
    assert lignes[-1]["phase"] == "sortie"
    assert all(o["phase"] != "init" for o in lignes if o["pas"] and o["phase"] != "sortie"), nom
    assert lignes[-1]["pas"] == nombre + 4
    assert lignes[-1]["presentations"] == int(dessins)
    # La présentation et les messages continuent pendant l'attente de l'écriture.
    groupes = []
    for o in lignes:
        if o["etat"] != "attente" or o["disque"] != "travail":
            continue
        if not groupes or o["age_disque_ms"] < groupes[-1][-1]["age_disque_ms"]:
            groupes.append([])
        groupes[-1].append(o)
    assert len(groupes) == 5, [len(g) for g in groupes]
    for g in groupes:
        assert g[-1]["age_disque_ms"] >= 900
        assert g[-1]["pompes"] > g[0]["pompes"]
        assert g[-1]["presentations"] > g[0]["presentations"]
        assert g[-1]["pas"] == g[0]["pas"]
    print(nom, "Fin observée des cinq attentes en ms", [g[-1]["age_disque_ms"] for g in groupes])
assert len({r["pas"] for r in resultats}) == 1
print("3 images et 4 points V3 identiques sur les cinq passages.")
with (base / "comparaison.csv").open("w", newline="") as out:
    table = csv.DictWriter(out, fieldnames=resultats[0].keys())
    table.writeheader()
    table.writerows(resultats)
for cle in ("us_pas", "ms_dessin"):
    a, b = [median(r[cle] for r in resultats if r["serie"].startswith(s)) for s in ("A", "B")]
    print(f"{cle} témoin {a:.4f}, actif {b:.4f}, écart {b-a:+.4f}, désactivé {resultats[-1][cle]:.4f}")
