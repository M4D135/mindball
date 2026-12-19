#!/usr/bin/env python3
"""Vérifie que le volume de l'occlusion correspond toujours au GLB rendu."""
from pathlib import Path
import subprocess
import sys
import tempfile

ferro=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as dossier:
    destination=Path(dossier)/"VolumeBumperDonnees.inl"
    subprocess.run([sys.executable,str(ferro/"moteur/bumper_occlusion.py"),str(destination)],check=True)
    assert destination.read_bytes()==(ferro/"VolumeBumperDonnees.inl").read_bytes()
print("Bumper : identiques au GLB courant, trois coquilles et volume CPU généré.")
