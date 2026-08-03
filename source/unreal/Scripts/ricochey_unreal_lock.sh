#!/usr/bin/env bash
# Verrou machine commun a tous les projets Unreal de david-pc.
# Ce fichier doit etre SOURCE par les harnais avant tout UE/UBT/UAT.
#
# IMPORTANT : le flock est une garde technique locale. Il ne remplace jamais la
# restitution humaine explicite de la fenetre partagee. Le nom du projet doit
# donc etre confirme dans KBZA_UNREAL_MANUAL_CLEARANCE avant toute acquisition.

KBZA_UNREAL_LOCK_FILE="${KBZA_UNREAL_LOCK_FILE:-/tmp/kbza-unreal-exclusive.lock}"

if [[ "${RICOCHEY_UNREAL_LOCK_HELD:-0}" == "1" ]]; then
  if [[ "${RICOCHEY_UNREAL_LOCK_FD:-}" =~ ^[0-9]+$ ]] &&
     [[ -e "/proc/$$/fd/$RICOCHEY_UNREAL_LOCK_FD" ]] &&
     [[ "$(readlink -f "/proc/$$/fd/$RICOCHEY_UNREAL_LOCK_FD" 2>/dev/null || true)" == "$KBZA_UNREAL_LOCK_FILE" ]]; then
    return 0
  fi

  echo "Etat de verrou Ricochey herite invalide; acquisition refusee" >&2
  unset RICOCHEY_UNREAL_LOCK_HELD RICOCHEY_UNREAL_LOCK_FD
  return 76
fi

if [[ "${KBZA_UNREAL_MANUAL_CLEARANCE:-}" != "Ricochey" ]]; then
  echo "Restitution humaine explicite requise avant tout acces Unreal Ricochey" >&2
  echo "Apres feu vert seulement: KBZA_UNREAL_MANUAL_CLEARANCE=Ricochey" >&2
  return 77
fi

if ! command -v flock >/dev/null 2>&1; then
  echo "flock est requis pour proteger les qualifications Unreal partagees" >&2
  return 69
fi

exec {RICOCHEY_UNREAL_LOCK_FD}>>"$KBZA_UNREAL_LOCK_FILE"
if ! flock -n "$RICOCHEY_UNREAL_LOCK_FD"; then
  echo "Moteur Unreal deja reserve par un autre projet: $KBZA_UNREAL_LOCK_FILE" >&2
  echo "Attendre sa restitution explicite; aucun processus moteur n'a ete lance." >&2
  return 75
fi

export RICOCHEY_UNREAL_LOCK_HELD=1
export RICOCHEY_UNREAL_LOCK_FD
export KBZA_UNREAL_LOCK_FILE

RICOCHEY_UNREAL_LOCK_OWNER_FILE="${KBZA_UNREAL_LOCK_FILE}.owner"
export RICOCHEY_UNREAL_LOCK_OWNER_FILE

printf '%s\n' \
  "project=Ricochey" \
  "pid=$$" \
  "started_utc=$(date -u +%Y-%m-%dT%H:%M:%SZ)" \
  "command=${0##*/}" \
  "manual_clearance=explicit" \
  "authority=flock" \
  "note=owner_file_is_informational_only" \
  > "$RICOCHEY_UNREAL_LOCK_OWNER_FILE"

ricochey_unreal_lock_release() {
  if [[ "${RICOCHEY_UNREAL_LOCK_HELD:-0}" != "1" ]]; then
    return 0
  fi

  if [[ -f "${RICOCHEY_UNREAL_LOCK_OWNER_FILE:-}" ]] &&
     grep -Fxq "pid=$$" "$RICOCHEY_UNREAL_LOCK_OWNER_FILE"; then
    rm -f -- "$RICOCHEY_UNREAL_LOCK_OWNER_FILE"
  fi

  if [[ "${RICOCHEY_UNREAL_LOCK_FD:-}" =~ ^[0-9]+$ ]]; then
    flock -u "$RICOCHEY_UNREAL_LOCK_FD" 2>/dev/null || true
    eval "exec ${RICOCHEY_UNREAL_LOCK_FD}>&-"
  fi

  unset RICOCHEY_UNREAL_LOCK_HELD RICOCHEY_UNREAL_LOCK_FD
}

# Le script appelant doit invoquer cette fonction dans son propre trap EXIT.
# Le descripteur reste de toute facon ferme par le noyau si le shell disparait;
# le fichier owner n'est qu'informatif et ne vaut jamais autorisation.

echo "Verrou Unreal acquis pour Ricochey: $KBZA_UNREAL_LOCK_FILE" >&2
