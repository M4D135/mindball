#!/usr/bin/env bash
set -euo pipefail
moteur="$(cd "$(dirname "$0")/../../ferro-rust" && pwd -P)"
cargo run --quiet --locked --offline --release --manifest-path "$moteur/ressources/Cargo.toml" -- "$@"
