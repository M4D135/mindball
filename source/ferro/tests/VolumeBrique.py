"""Verrouille le volume CPU à l'export réel et lance sa recette portable."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ferro = Path(__file__).resolve().parents[1]
sys.dont_write_bytecode = True
sys.path.insert(0,str(ferro/"moteur"))
from brique_occlusion import entete
assert (ferro/"VolumeBriqueDonnees.inl").read_text(encoding="utf-8")==entete()
with tempfile.TemporaryDirectory() as dossier:
    exe = Path(dossier)/"test-brique"
    subprocess.run([sys.argv[1] if len(sys.argv)>1 else os.environ.get("CXX","c++"),
                    "-std=c++20","-O2","-ffp-contract=off",f"-I{ferro}",
                    f"-I{ferro / 'heritage/moteur/Public'}",
                    str(ferro/"tests/VolumeBrique.cpp"),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
