"""Compare les huit captures RGB du kit Windows sur une même machine."""
from pathlib import Path
import sys

TAILLE = 640 * 414 * 3
NOMS = {f"Vol-{i}.rgb" for i in (1, 96, 144, 216, 351, 521, 840, 1497)}
MATIERES = {
    "000000": "fond",
    "2b4d6b": "paroi",
    "7a3b42": "sas",
    "00ffff": "raquette",
    "ffff00": "bille",
}


def charger(dossier, pilote):
    p = dossier / ("texture-" + pilote + "-capture")
    log = (p / "essai.log").read_text(encoding="utf-8").splitlines()
    type_demande = "HARDWARE" if pilote == "gpu" else "WARP"
    requis = [
        f"VIRAGES pilote=D3D_DRIVER_TYPE_{type_demande} creation=0x00000000 repli=non",
        "HORS_ECRAN images=8 lectures=8 presents=0 fin_gpu=1",
    ]
    traces = [s for s in log if s.startswith("TRACE ")]
    if (not all(s in log for s in requis) or not any(s.startswith("PASS menu") for s in log)
            or not any(s.startswith("DXGI vendeur=") and " refus=0 " in s for s in log)
            or len(traces) != 2018 or {f.name for f in p.glob("*.rgb")} != NOMS):
        raise ValueError(f"Recette non vérifiée ou incomplète {p}")
    return p, traces


def comparer(dossier):
    ref, traces = charger(dossier, "warp")
    gpu, essais = charger(dossier, "gpu")
    if essais != traces:
        raise ValueError("Les états ne coïncident pas sur cette machine")
    ecarts = 0
    objets = {"bille": 0, "raquette": 0}
    for nom in sorted(NOMS):
        a = (ref / nom).read_bytes()
        b = (gpu / nom).read_bytes()
        if len(a) != TAILLE or len(b) != TAILLE:
            raise ValueError(f"Taille incorrecte {nom}")
        if a == b:
            continue
        for i in range(0, TAILLE, 3):
            if a[i:i+3] == b[i:i+3]:
                continue
            gauche, droite = (MATIERES[p[i:i+3].hex()] for p in (a, b))
            for objet in objets:
                objets[objet] += int(objet in (gauche, droite))
            ecarts += 1
            if ecarts <= 10:
                print(nom, "x", i//3 % 640, "y", i//(640*3), "WARP", gauche, "GPU", droite)
    print("Pixels différents", ecarts, "sur", len(NOMS)*TAILLE//3, "dont", objets)
    return int(ecarts != 0)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("Usage : python3 ComparerTexturesVirages.py DOSSIER_PREUVES")
    sys.exit(comparer(Path(sys.argv[1])))
