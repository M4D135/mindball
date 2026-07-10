#!/bin/bash
# Lance tous les tests headless du cœur Ricochey. Chaque tests/test_*.gd doit print ✅ et quit(0).
#
# Usage :
#   ./run-tests.sh            → lance tous les test_*.gd (goldens + robustesse + UI/platforme)
#   ./run-tests.sh --regen    → RECALCULE les goldens (level_ref_ext.json) AVANT de tester
#                               (à lancer après un changement DÉLIBÉRÉ de la génération de niveaux)
#   GODOT=/chemin/godot ./run-tests.sh
#
# Binaire Godot : $GODOT, sinon ~/bin/godot, sinon godot/godot4 du PATH, sinon l'app Mac.
set -uo pipefail
GODOT="${GODOT:-}"
if [ -z "$GODOT" ]; then
  for cand in "$HOME/bin/godot" "$(command -v godot 2>/dev/null)" "$(command -v godot4 2>/dev/null)" "/Applications/Godot.app/Contents/MacOS/Godot"; do
    if [ -n "$cand" ] && [ -x "$cand" ]; then GODOT="$cand"; break; fi
  done
fi
if [ -z "$GODOT" ] || [ ! -x "$GODOT" ]; then echo "❌ Godot introuvable (définis \$GODOT)"; exit 2; fi
cd "$(dirname "$0")"

# Regen goldens si demandé (uniquement l'étendu Godot-courant ; le golden TS reste gelé).
if [ "${1:-}" = "--regen" ]; then
  echo "🔄 Régénération du golden étendu (level_ref_ext.json)…"
  "$GODOT" --headless --path . --script res://tests/regen_golden_ext.gd 2>&1 | grep -E 'REGEN-EXT' || true
fi

# Import (recompile les .gd) une fois pour toutes avant la boucle de tests.
"$GODOT" --headless --path . --import --quit >/dev/null 2>&1

fail=0
pass=0
total=0
echo "─── Tests du cœur Ricochey ───"
for t in tests/test_*.gd; do
  total=$((total + 1))
  out=$("$GODOT" --headless --path . --script "res://$t" 2>&1)
  code=$?
  line=$(echo "$out" | grep -E "✅|❌" | tail -1)
  echo "$(basename "$t"): ${line:-(pas de verdict)}"
  if [ $code -ne 0 ]; then
    fail=$((fail + 1))
    echo "$out" | grep -E "attendu|FAIL|MISMATCH|diverg|❌" | head -4
  else
    pass=$((pass + 1))
  fi
done
echo "─── ${pass}/${total} tests verts ───"
if [ $fail -eq 0 ]; then
  echo "✅ TOUS LES TESTS GODOT VERTS"
  exit 0
else
  echo "❌ ${fail} test(s) échouent"
  exit 1
fi
