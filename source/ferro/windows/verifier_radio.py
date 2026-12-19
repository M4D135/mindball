"""Comparer deux vrais mixeurs Win32, seules Brume/Colle diffèrent."""
from pathlib import Path
import subprocess
import sys
exe, temoin = (Path(arg).resolve() for arg in sys.argv[1:3])
d = Path(sys.argv[3]) / "Radio-Intense-Windows"
d.mkdir(exist_ok=True, parents=True)
for variante, binaire in (("version", exe), ("temoin", temoin)):
    for genre in ("fog", "glue", "ganja", "slow", "fast"):
        modes = ("actif", "sec", "non-pris")
        if variante == "version":
            modes += ("confort", "confort-chaud")
        if genre not in ("fog", "glue"):
            modes = ("actif",)
        for mode in modes:
            nom = d / f"{genre}-{mode}-{variante}"
            with nom.with_suffix(".log").open("wb") as sortie:
                subprocess.run([str(binaire),genre,mode,str(nom.with_suffix(".f32"))],
                               check=True,stdout=sortie,stderr=subprocess.STDOUT)
subprocess.run([sys.executable,"-X","utf8",str(Path(__file__).resolve().parent.parent/"tests"/"ComparerRadioIntense.py"),
                str(d)],check=True)
