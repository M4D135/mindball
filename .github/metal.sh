#!/bin/bash
# Sur les hôtes virtualisés, le pilote peut dépasser son délai à froid.
# Relancer une seule fois exactement la même séquence, sans réduire la définition.
set -eu -o pipefail
journal=$(mktemp)
trap 'rm -f "$journal"' EXIT
if "$@" 2>&1 | tee "$journal"; then
    exit 0
else
    code=$?
fi
if ! grep -Fq 'kIOGPUCommandBufferCallbackErrorTimeout' "$journal"; then
    exit "$code"
fi
echo '::warning::Délai du pilote Metal dépassé. Seconde tentative aux mêmes réglages.'
"$@"
