"""Panorama de luminaires original pour FERRO, sans image en entrée.

Le jeu échantillonne une radiance linéaire et n'a besoin ni d'une photo HDR
ni d'un rendu d'éditeur. La géométrie des luminaires ci-dessous est créée en
coordonnées sphériques : un fond bleu nuit, deux bandes de récupération,
une rampe pêche et une rampe menthe, puis les grandes boîtes d'éclairage.
1024 × 512 pixels half float RGBA ; intensités HDR réelles (supérieures à 1).
"""
from pathlib import Path
from math import cos, exp, pi, sin
import struct
import sys

LARGEUR, HAUTEUR = 1024, 512
PIXEL = struct.Struct("<4e")

# Position, demi-douceurs horizontale/verticale, radiance linéaire.
# Ces boîtes ne proviennent d'aucune donnée photo ni de fichier converti.
BALISES = (
    (.063, .485, .021, .036, (.54, 2.25, 2.84)),
    (.183, .513, .039, .043, (.48, 1.57, 2.71)),
    (.286, .459, .014, .051, (1.32, 2.06, 3.13)),
    (.399, .505, .031, .039, (.77, 1.42, 2.18)),
    (.539, .546, .025, .049, (2.27, .61, 2.40)),
    (.653, .483, .032, .044, (2.95, 1.05, 2.52)),
    (.784, .511, .041, .030, (1.82, .58, 2.82)),
    (.903, .466, .021, .051, (2.34, 1.35, 3.04)),
)

def douce(distance, rayon):
    return exp(-.72 * (distance / rayon) ** 4)

def circulaire(u, centre):
    return abs((u - centre + .5) % 1.0 - .5)

def calculer(sortie):
    # Facteurs séparables : éclairage propre et léger au build.
    colonnes = []
    for x in range(LARGEUR):
        u = (x + .5) / LARGEUR
        a = 2*pi*u
        chaud = .5 + .5*cos(a - 4.49)
        frange = .96 + .042*cos(5*a + .77) + .032*sin(9*a - .14)
        colonnes.append((chaud, frange,
                         tuple(douce(circulaire(u, bu), ru) for bu, _, ru, _, _ in BALISES)))

    sommet = 0.0
    with sortie.open("wb") as o:
        o.write(struct.pack("<II", LARGEUR, HAUTEUR))
        for y in range(HAUTEUR):
            v = (y + .5) / HAUTEUR
            ciel = .33 + .67*(1-v)
            liseres = exp(-((v-.5)/.109)**4)
            plaques = tuple(douce(v - bv, rv) for _, bv, _, rv, _ in BALISES)
            ligne = bytearray()
            for chaud, frange, barres in colonnes:
                r = .106*ciel + liseres*(.058 + .43*chaud)*frange
                g = .055*ciel + liseres*(.117 + .27*(1-chaud))*frange
                b = .226*ciel + liseres*(.63 + .14*(1-chaud))*frange
                for largeur, hauteur, (_, _, _, _, (rr, gg, bb)) in zip(barres, plaques, BALISES):
                    lampe = largeur*hauteur
                    r += lampe*rr
                    g += lampe*gg
                    b += lampe*bb
                sommet = max(sommet,r,g,b)
                ligne.extend(PIXEL.pack(r,g,b,1.))
            o.write(ligne)
    print(f"Environnement procédural Ricochey : {LARGEUR} × {HAUTEUR}, radiance maximale {sommet:.2f}.")

if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("Usage : environnement.py Neons.rgba16f")
    calculer(Path(sys.argv[1]))
