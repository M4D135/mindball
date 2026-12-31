#!/usr/bin/env bash
# Exporter le fond commun à partir de Ferro sans compiler l’hôte Mac.
set -euo pipefail
f="$(cd "$(dirname "$0")/../.." && pwd -P)"
out="${1:?Indiquer la construction de Mindball sur Mac}"
MACOSX_DEPLOYMENT_TARGET=15.0 cargo run --quiet --locked --offline --release \
    --manifest-path "$f/../../ferro-rust/arcade/Cargo.toml" --target-dir "${CARGO_TARGET_DIR:-$out/semis/target}" \
    --features quartz --example calque -- "${2:?Indiquer le fichier à produire}"
