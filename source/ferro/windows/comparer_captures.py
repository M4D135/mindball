"""Mesure le rendu, sans assimiler une pose identique à une image identique."""
import argparse
import struct
from pathlib import Path


def lire(path):
    if path.suffix.lower() == ".bmp":
        octets = path.read_bytes()
        marque, _, _, _, offset = struct.unpack_from("<2sIHHI", octets)
        _, largeur, hauteur, plans, bits, compression = struct.unpack_from("<IiiHHI", octets, 14)
        if marque != b"BM" or plans != 1 or bits != 32 or compression != 0:
            raise ValueError(f"BMP 32 bits non compressé attendu : {path}")
        if largeur <= 0 or hauteur == 0:
            raise ValueError("Dimensions BMP invalides")
        rangs = range(abs(hauteur)) if hauteur < 0 else range(hauteur - 1, -1, -1)
        rgb = bytearray()
        for y in rangs:
            debut = offset + y * largeur * 4
            ligne = octets[debut:debut + largeur * 4]
            for i in range(0, len(ligne), 4):
                rgb.extend((ligne[i + 2], ligne[i + 1], ligne[i]))
        if len(rgb) != 3 * largeur * abs(hauteur):
            raise ValueError("BMP tronqué")
        return (largeur, abs(hauteur)), rgb

    from PIL import Image  # uniquement pour PNG Metal, facultatif en CI Windows
    with Image.open(path) as image:
        return image.size, image.convert("RGB").tobytes()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("a", type=Path)
    parser.add_argument("b", type=Path)
    parser.add_argument("--min-pixels", type=int, default=0,
                        help="assure qu'une modification A/B est réellement visible")
    args = parser.parse_args()
    dim_a, a = lire(args.a)
    dim_b, b = lire(args.b)
    if dim_a != dim_b:
        parser.error(f"tailles différentes : {dim_a} et {dim_b}")
    nombre = len(a) // 3
    difference = [abs(x-y) for x, y in zip(a, b)]
    pixels = sum(max(difference[i:i+3]) >= 3 for i in range(0, len(a), 3))
    print(f"{dim_a[0]}×{dim_a[1]} : {pixels}/{nombre} pixels changent "
          f"(seuil 3/255), erreur moyenne RVB {sum(difference)/len(a):.3f}/255")
    return int(pixels < args.min_pixels)


if __name__ == "__main__":
    raise SystemExit(main())
