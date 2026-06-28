#!/bin/bash
# Lance tous les tests headless du portage Godot. Chaque test/test_*.gd doit print ✅ et quit(0).
# Binaire Godot : $GODOT, sinon ~/bin/godot, sinon godot/godot4 du PATH, sinon le chemin Mac.
GODOT="${GODOT:-}"
if [ -z "$GODOT" ]; then
  for cand in "$HOME/bin/godot" "$(command -v godot 2>/dev/null)" "$(command -v godot4 2>/dev/null)" "/Applications/Godot.app/Contents/MacOS/Godot"; do
    if [ -n "$cand" ] && [ -x "$cand" ]; then GODOT="$cand"; break; fi
  done
fi
if [ -z "$GODOT" ] || [ ! -x "$GODOT" ]; then echo "❌ Godot introuvable (définis \$GODOT)"; exit 2; fi
cd "$(dirname "$0")"
"$GODOT" --headless --path . --import >/dev/null 2>&1
fail=0
for t in tests/test_*.gd; do
  out=$("$GODOT" --headless --path . --script "res://$t" 2>&1)
  code=$?
  line=$(echo "$out" | grep -E "✅|❌" | tail -1)
  echo "$(basename "$t"): ${line:-(pas de verdict)}"
  if [ $code -ne 0 ]; then fail=1; echo "$out" | grep -E "attendu|FAIL|MISMATCH" | head -4; fi
done
[ $fail -eq 0 ] && echo "✅ TOUS LES TESTS GODOT VERTS" || echo "❌ DES TESTS ÉCHOUENT"
exit $fail
