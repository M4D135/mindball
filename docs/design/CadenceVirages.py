"""Mesure hors écran avec les deux demi-images du raté et de l'arrivée."""
import math
import statistics
import sys
from pathlib import Path


def bilan(fichier):
    lignes = fichier.read_text(encoding="utf-8", errors="replace").splitlines()
    frames = [l.split() for l in lignes if l.startswith("CADENCE ")]
    if len(frames) != 1010 or not any(l.startswith("PASS menu") for l in lignes):
        raise ValueError(f"{fichier} : parcours ou retour incomplet")
    api = frames[0][1]
    if api not in ("Metal", "WARP"):
        raise ValueError(api)
    for i, ligne in enumerate(frames, 1):
        pas = 1 if i in (261, 1010) else 2
        if (ligne[1:4] != [api, str(i), str(pas)] or len(ligne) != (6 if api == "Metal" else 5)
                or not all(math.isfinite(float(v)) and float(v) > 0 for v in ligne[4:])):
            raise ValueError(f"{fichier} : image invalide {i}")
    print(fichier.name, api, "1010 images, 2018 pas, aucun retrait")
    for j, nom in enumerate(("total", "GPU") if api == "Metal" else ("total",), 4):
        ms = sorted(float(l[j]) for l in frames)
        p95 = ms[math.ceil(.95 * len(ms))-1]
        p99 = ms[math.ceil(.99 * len(ms))-1]
        print(f"{nom} ms moyenne {statistics.mean(ms):.3f} médiane {statistics.median(ms):.3f}"
              f" p95 {p95:.3f} p99 {p99:.3f} max {max(ms):.3f}"
              f" au-dessus de 1/60 s {sum(t > 1000/60 for t in ms)}")


if __name__ == "__main__":
    for chemin in sys.argv[1:]:
        bilan(Path(chemin))
