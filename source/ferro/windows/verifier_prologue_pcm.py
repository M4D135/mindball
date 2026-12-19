"""Rejoue les trois prises du prologue et vérifie le PCM du vrai mixeur."""
from pathlib import Path
import subprocess
import sys

exe, build, comparer = map(Path, sys.argv[1:])
preuves = build / "Prologue-PCM"
preuves.mkdir(exist_ok=True, parents=True)
for nom in ("life", "multi", "bigger", "fog"):
    modes = ("non-pris",) if nom == "fog" else (
        "actif", "sec", "confort", "confort-chaud", "non-pris"
    )
    for mode in modes:
        prefixe = preuves / f"{nom}-{mode}"
        with Path(str(prefixe) + ".log").open("wb") as sortie:
            subprocess.run([exe, nom, mode, Path(str(prefixe) + ".f32")], check=True, stdout=sortie)
subprocess.run(
    [sys.executable, "-X", "utf8", comparer, preuves, preuves], check=True
)
