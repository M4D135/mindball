"""Track non-byte-deterministic Blender exports by deterministic input/output hashes."""

from __future__ import annotations

import argparse
import subprocess
import sys
from pathlib import Path


SCRIPT_PATH = Path(__file__).resolve()
SCRIPT_DIR = SCRIPT_PATH.parent
if str(SCRIPT_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPT_DIR))

from ricochey_asset_state import fingerprint_files, state_matches, write_state


PROJECT_ROOT = SCRIPT_DIR.parent.resolve()
STATE_FILE = PROJECT_ROOT / "SourceAssets" / "ImportState" / "geometry_sources.json"
STATE_HELPER = SCRIPT_DIR / "ricochey_asset_state.py"
INPUT_FILES = (
    SCRIPT_PATH,
    STATE_HELPER,
    SCRIPT_DIR / "build_3d_assets.sh",
    SCRIPT_DIR / "validate_3d_assets.py",
    PROJECT_ROOT / "SourceAssets" / "RicocheyKit" / "generate_ricochey_kit.py",
)


def blender_version(blender: Path) -> str:
    completed = subprocess.run(
        [str(blender), "--version"],
        check=True,
        capture_output=True,
        text=True,
    )
    first_line = completed.stdout.splitlines()
    if not first_line:
        raise RuntimeError(f"Unable to identify Blender: {blender}")
    return first_line[0].strip()


def generated_outputs(output_dir: Path) -> list[Path]:
    if not output_dir.is_dir():
        return []
    return sorted(
        (
            path
            for path in output_dir.rglob("*")
            if path.is_file() and not path.name.startswith(".")
        ),
        key=lambda path: path.as_posix(),
    )


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("action", choices=("check", "write"))
    parser.add_argument("--blender", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()

    output_dir = args.output.resolve()
    default_output = (
        PROJECT_ROOT / "SourceAssets" / "RicocheyKit" / "Generated"
    ).resolve()
    if output_dir != default_output:
        raise RuntimeError(
            f"Tracked 3D state only supports the canonical output: {default_output}"
        )

    outputs = generated_outputs(output_dir)
    input_identity = {
        "blender": blender_version(args.blender.resolve()),
        "fingerprint_sha256": fingerprint_files(INPUT_FILES, PROJECT_ROOT),
        "generator": "Ricochey3DSources",
        "schema": 1,
    }
    if args.action == "check":
        return 0 if state_matches(
            STATE_FILE,
            input_identity,
            outputs,
            PROJECT_ROOT,
        ) else 1

    if not outputs:
        raise RuntimeError(f"No generated 3D output to track: {output_dir}")
    write_state(STATE_FILE, input_identity, outputs, PROJECT_ROOT)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
