"""Vérifie que la surimpression affecte les consoles, pas l'axe du vaisseau."""
from pathlib import Path
import sys
from comparer_captures import lire


def lire_vue(dossier, nom):
    return lire(dossier / f"Cockpit-Windows-{nom}.bmp")


def changements(dossier, affiche, temoin):
    (w, h), avec = lire_vue(dossier, affiche)
    taille, sans = lire_vue(dossier, temoin)
    assert (w, h) == taille
    coins = centre = magenta = 0
    for y in range(h):
        for x in range(w):
            i = (y * w + x) * 3
            a, b = avec[i:i + 3], sans[i:i + 3]
            if any(abs(p - q) >= 3 for p, q in zip(a, b)):
                if .34 * w <= x <= .66 * w and .37 * h <= y <= .65 * h:
                    centre += 1
                if x < .20 * w or x > .80 * w:
                    coins += 1
                if y < .3 * h and a[0] > 170 and a[0] > a[1] + 45 and a[2] > a[1] + 25:
                    magenta += 1
    print(f"{affiche}, {w}x{h}: {coins} pixels de console, {magenta} accents magenta, {centre} pixels modifiés sur l'axe.")
    assert coins > 900 and magenta > 20 and centre == 0


if __name__ == "__main__":
    dossier = Path(sys.argv[1])
    changements(dossier, "Voyage", "sans-HUD")
    changements(dossier, "Confort", "Confort-sans-HUD")
    (w, h), pause = lire_vue(dossier, "Pause")
    _, confort = lire_vue(dossier, "Confort")
    fraction = sum(pause[(y*w+x)*3:(y*w+x)*3+3] != confort[(y*w+x)*3:(y*w+x)*3+3]
                   for y in range(h*46//100, h*54//100) for x in range(w//3, 2*w//3))
    assert fraction > 100, fraction
