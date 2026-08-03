"""Fail-closed fingerprints for deterministic Ricochey Unreal asset imports."""

from __future__ import annotations

import hashlib
import json
import os
from pathlib import Path
from typing import Iterable


BUFFER_SIZE = 1024 * 1024


def file_sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        while chunk := stream.read(BUFFER_SIZE):
            digest.update(chunk)
    return digest.hexdigest()


def fingerprint_files(paths: Iterable[Path], project_root: Path) -> str:
    root = project_root.resolve()
    resolved = sorted({path.resolve() for path in paths}, key=lambda path: path.as_posix())
    digest = hashlib.sha256()
    for path in resolved:
        if not path.is_file():
            raise RuntimeError(f"Fingerprint input missing: {path}")
        try:
            relative = path.relative_to(root).as_posix()
        except ValueError as error:
            raise RuntimeError(f"Fingerprint input outside project: {path}") from error
        digest.update(relative.encode("utf-8"))
        digest.update(b"\0")
        with path.open("rb") as stream:
            while chunk := stream.read(BUFFER_SIZE):
                digest.update(chunk)
        digest.update(b"\0")
    return digest.hexdigest()


def _relative_output_map(outputs: Iterable[Path], project_root: Path) -> dict[str, Path]:
    root = project_root.resolve()
    result: dict[str, Path] = {}
    for path in outputs:
        resolved = path.resolve()
        try:
            relative = resolved.relative_to(root).as_posix()
        except ValueError as error:
            raise RuntimeError(f"Tracked output outside project: {path}") from error
        if relative in result:
            raise RuntimeError(f"Duplicate tracked output: {relative}")
        result[relative] = resolved
    return result


def state_matches(
    state_file: Path,
    input_identity: dict[str, object],
    outputs: Iterable[Path],
    project_root: Path,
) -> bool:
    try:
        state = json.loads(state_file.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return False
    if state.get("input") != input_identity:
        return False

    output_map = _relative_output_map(outputs, project_root)
    recorded = state.get("outputs")
    if not isinstance(recorded, dict) or set(recorded) != set(output_map):
        return False
    for relative, path in output_map.items():
        if not path.is_file() or recorded.get(relative) != file_sha256(path):
            return False
    return True


def write_state(
    state_file: Path,
    input_identity: dict[str, object],
    outputs: Iterable[Path],
    project_root: Path,
) -> None:
    output_map = _relative_output_map(outputs, project_root)
    missing = [relative for relative, path in output_map.items() if not path.is_file()]
    if missing:
        raise RuntimeError(f"Tracked import outputs missing: {', '.join(missing)}")

    payload = {
        "input": input_identity,
        "outputs": {
            relative: file_sha256(path)
            for relative, path in sorted(output_map.items())
        },
    }
    state_file.parent.mkdir(parents=True, exist_ok=True)
    temporary = state_file.with_name(f".{state_file.name}.tmp-{os.getpid()}")
    try:
        temporary.write_text(
            json.dumps(payload, indent=2, sort_keys=True) + "\n",
            encoding="utf-8",
        )
        os.replace(temporary, state_file)
    finally:
        if temporary.exists():
            temporary.unlink()
