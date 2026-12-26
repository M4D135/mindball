"""Coût du programme du Récif seul, sans pilote vidéo ni fenêtre."""
from pathlib import Path
import subprocess
import sys
import time

# Les variantes spécialisées ne sont que des sondes. Elles ne sont jamais
# substituées au programme général ni distribuées avec le jeu.
ESSAIS = {
    "normal": (-1, ["/O1"]),
    "boucles": (-1, ["/O1", "/Gfp"]),
    "sans-optimisation": (-1, ["/Od"]),
    "bloc": (3, ["/O1"]),
    "paroi": (0, ["/O1"]),
}


def mesurer(fxc, essai):
    matiere, options = ESSAIS[essai]
    sortie = Path("recif.cso")
    args = [fxc, "/nologo", *options, "/E", "surface", "/T", "ps_5_0",
            "/DTRIP_kLieuGenre=1", "/DTRIP_kLieuVariante=1",
            "/DTRIP_kLieuQuitte=0", f"/DTRIP_matiereFixe={matiere}",
            "/Fo", str(sortie), "hlsl/surface.hlsl"]
    debut = time.monotonic()
    try:
        p = subprocess.run(args, capture_output=True, timeout=300)
    except subprocess.TimeoutExpired:
        print(f"{essai} a dépassé 300 s dans FXC seul")
        return 2
    duree = time.monotonic() - debut
    if p.returncode:
        for ligne in (p.stderr + p.stdout).decode("utf-8", "replace").splitlines():
            if "error" in ligne.lower():
                print(ligne[:300])
        return 1
    print(f"{essai} en {duree:.3f} s, {sortie.stat().st_size} octets")
    return 0


if __name__ == "__main__":
    sys.exit(mesurer(*sys.argv[1:]))
