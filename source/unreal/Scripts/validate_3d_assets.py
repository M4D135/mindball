#!/usr/bin/env python3
"""Fail-fast validation for the generated Ricochey Blender kit."""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path


EXPECTED = {
    "SM_RicocheyBall": {
        "triangles": (8_000, 10_000),
        "dimensions": ((99.0, 101.0), (99.0, 101.0), (99.0, 101.0)),
    },
    "SM_RicocheyPaddleBeam": {
        "triangles": (12, 12),
        "dimensions": ((99.0, 101.0), (99.0, 101.0), (99.0, 101.0)),
        # A raw 12-triangle cube compresses to a very small GLB.  Its exact
        # topology, dimensions, checksum, and GLB header are verified below,
        # so a 5 KB blanket threshold would reject the clean reference mesh.
        "minimum_bytes": 1_000,
    },
    "SM_RicocheyPickup": {
        "triangles": (4_000, 20_000),
        "dimensions": ((65.0, 110.0), (15.0, 35.0), (65.0, 110.0)),
    },
    "SM_RicocheyCylinder": {
        "triangles": (180, 220),
        "dimensions": ((99.0, 101.0), (99.0, 101.0), (99.0, 101.0)),
        "minimum_bytes": 1_000,
    },
    "SM_RicocheyCone": {
        "triangles": (90, 110),
        "dimensions": ((99.0, 101.0), (99.0, 101.0), (99.0, 101.0)),
        "minimum_bytes": 1_000,
    },
    "SM_RicocheyPyramid": {
        "triangles": (6, 6),
        "dimensions": ((99.0, 101.0), (99.0, 101.0), (99.0, 101.0)),
        "minimum_bytes": 1_000,
    },
    "SM_RicocheyMagnetBody": {
        "triangles": (150, 170),
        "dimensions": ((145.0, 147.0), (167.0, 169.0), (43.0, 45.0)),
        "minimum_bytes": 2_000,
    },
    "SM_RicocheyMagnetTips": {
        "triangles": (24, 24),
        "dimensions": ((25.0, 27.0), (167.0, 169.0), (43.0, 45.0)),
        "minimum_bytes": 1_000,
    },
    # Pickup variants share the legacy pickup footprint: silhouette facing
    # the player, thin along the corridor axis, pivot on the gameplay origin.
    "SM_RicocheyPickupLife": {
        "triangles": (60, 60),
        # Le bevel 3.0 du coeur rabote ~0.9 en hauteur : 74.18 mesure.
        "dimensions": ((79.0, 81.0), (23.0, 25.0), (73.0, 77.0)),
        "minimum_bytes": 1_000,
    },
    "SM_RicocheyPickupShield": {
        "triangles": (58, 58),
        "dimensions": ((73.0, 76.0), (27.0, 29.0), (83.5, 87.0)),
        "minimum_bytes": 1_000,
    },
    "SM_RicocheyPickupX2": {
        "triangles": (40, 40),
        "dimensions": ((83.5, 87.0), (21.0, 23.0), (77.5, 81.0)),
        "minimum_bytes": 1_000,
    },
    "SM_RicocheyPickupGeneric": {
        "triangles": (8, 8),
        "dimensions": ((61.5, 65.0), (61.5, 65.0), (85.5, 89.0)),
        "minimum_bytes": 1_000,
    },
    # Gameplay props keep the 100 cm obstacle bounds so the pawn's Size/100
    # relative scaling stays exact.
    "SM_RicocheyBumper": {
        "triangles": (4_500, 4_900),
        "dimensions": ((99.0, 101.0), (99.0, 101.0), (99.0, 101.0)),
    },
    "SM_RicocheyBrick": {
        "triangles": (60, 60),
        "dimensions": ((99.0, 101.0), (99.0, 101.0), (99.0, 101.0)),
        "minimum_bytes": 1_000,
    },
    "SM_RicocheyFinish": {
        "triangles": (36, 36),
        "dimensions": ((99.0, 101.0), (11.0, 13.0), (99.0, 101.0)),
        "minimum_bytes": 1_000,
    },
}


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def fail(message: str) -> None:
    raise SystemExit(f"RICOCHEY_3D_ASSET_ERROR: {message}")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", type=Path, required=True)
    args = parser.parse_args()
    manifest_path = args.root / "asset_manifest.json"
    preview_path = args.root / "RicocheyKit_preview.png"
    if not manifest_path.is_file():
        fail(f"missing {manifest_path}")
    if not preview_path.is_file() or preview_path.stat().st_size < 10_000:
        fail("missing or empty visual preview")

    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    assets = {entry["name"]: entry for entry in manifest.get("assets", [])}
    if set(assets) != set(EXPECTED):
        fail(f"unexpected assets: {sorted(assets)}")

    for name, limits in EXPECTED.items():
        entry = assets[name]
        triangle_min, triangle_max = limits["triangles"]
        if not triangle_min <= int(entry["triangles"]) <= triangle_max:
            fail(f"{name}: triangle budget {entry['triangles']}")
        dimensions = [float(value) for value in entry["dimensions_cm"]]
        if not all(
            minimum <= value <= maximum
            for value, (minimum, maximum) in zip(dimensions, limits["dimensions"])
        ):
            fail(f"{name}: invalid dimensions {dimensions}")

        for kind in ("fbx", "glb"):
            item = entry[kind]
            path = args.root / item["file"]
            minimum_bytes = int(limits.get("minimum_bytes", 5_000))
            if not path.is_file() or path.stat().st_size < minimum_bytes:
                fail(f"{name}: missing or empty {kind}")
            if sha256(path) != item["sha256"]:
                fail(f"{name}: {kind} checksum mismatch")
        glb_path = args.root / entry["glb"]["file"]
        if glb_path.read_bytes()[:4] != b"glTF":
            fail(f"{name}: invalid GLB header")

    print("RICOCHEY_3D_ASSETS_VALID")


if __name__ == "__main__":
    main()
