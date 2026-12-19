"""Rejoue le vrai mixeur sans périphérique et remet les preuves WAV à la CI."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

exe, dest = map(Path, sys.argv[1:3])
with tempfile.TemporaryDirectory() as temporaire:
    d = Path(temporaire)
    for k, modes in {
        "slow": ("actif", "dub", "sec", "dub-confort"),
        "fog": ("actif", "dub"),
        "ganja": ("actif", "confort"),
    }.items():
        for m in modes:
            nom = f"{k}-{m}"
            p = subprocess.run([exe, k, m, d/(nom+".f32")], check=True, stdout=subprocess.PIPE)
            texte = p.stdout.decode("utf-8", errors="replace")
            (d/(nom+".log")).write_text(texte, encoding="utf-8")
            print(texte.strip())
    p = subprocess.run([sys.executable, Path(__file__).parent.parent/"tests/ComparerDubGanja.py",
                        d, dest/"Dub-Windows"], check=True, capture_output=True,
                      env={**os.environ, "PYTHONIOENCODING": "utf-8"})
    s = p.stdout.decode("utf-8")
    print(s, end="")
    (dest/"Dub-Windows"/"Mesures.txt").write_text(s, encoding="utf-8")
