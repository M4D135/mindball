#!/bin/zsh
# Flotte Codex : un agent GPT specialise par sous-systeme, en parallele, lecture seule.
CODEX="/Applications/Codex.app/Contents/Resources/codex"
ROOT="/Users/david/Projets/RICOCHEY_PACK"
DIR="$ROOT/.codex"
NAMES=(game level rng render tests platform port3d backlog convlog)

echo "=== Lancement flotte Codex (${#NAMES[@]} agents) $(date) ==="
pids=()
for n in $NAMES; do
  echo "  -> agent: $n"
  "$CODEX" exec \
    -C "$ROOT" \
    --skip-git-repo-check \
    -s read-only \
    --ephemeral \
    -o "$DIR/out_$n.md" \
    - < "$DIR/p_$n.txt" > "$DIR/log_$n.txt" 2>&1 &
  pids+=($!)
  sleep 3   # decale les demarrages pour amortir le rate-limit
done

echo "=== ${#pids[@]} agents lances, attente... ==="
fail=0
for p in $pids; do
  wait $p || fail=$((fail+1))
done

echo ""
echo "=== FLOTTE TERMINEE $(date) — echecs: $fail ==="
echo "=== Tailles des sorties: ==="
for n in $NAMES; do
  if [ -s "$DIR/out_$n.md" ]; then
    printf "  out_%-9s %6s octets\n" "$n.md" "$(wc -c < "$DIR/out_$n.md" | tr -d ' ')"
  else
    printf "  out_%-9s VIDE/ABSENT (voir log_%s.txt)\n" "$n.md" "$n"
  fi
done
