"""Joue chaque choix exclusif dans le vrai mixeur sans périphérique."""
from pathlib import Path
import subprocess
import sys
exe,dossier=Path(sys.argv[1]).resolve(),Path(sys.argv[2])/"Choix-Audio-Windows"
dossier.mkdir(exist_ok=True,parents=True)
for genre in ("realite-rouge","realite-bleue"):
    for mode in ("actif","sec","confort"):
        racine=dossier/f"{genre}-{mode}"
        with racine.with_suffix(".log").open("wb") as sortie:
            subprocess.run([str(exe),genre,mode,str(racine.with_suffix(".f32"))],
                           check=True,stdout=sortie,stderr=subprocess.STDOUT)
subprocess.run([sys.executable,str(Path(__file__).resolve().parent.parent/"tests"/"ComparerChoixRealite.py"),
                str(dossier)],check=True)
