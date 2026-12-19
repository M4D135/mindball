"""Lance les deux prises PCM communes et leur comparateur sur Windows."""
from pathlib import Path
import subprocess
import sys
import tempfile

exe,build,compare=map(Path,sys.argv[1:4])
with tempfile.TemporaryDirectory(prefix="relais-",dir=build) as temporaire:
    d=Path(temporaire)
    for mode in ("actif","temoin"):
        with (d/f"{mode}.log").open("wb") as sortie:
            subprocess.run([exe,mode,d/f"{mode}.f32"],stdout=sortie,check=True)
        print((d/f"{mode}.log").read_text(encoding="utf-8"),end="")
    subprocess.run([sys.executable,compare,d],check=True)
