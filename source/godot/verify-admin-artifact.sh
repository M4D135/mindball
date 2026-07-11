#!/usr/bin/env bash
# Vérifie la frontière physique entre paquets commerciaux et maquette admin.
set -euo pipefail

if [[ $# -lt 2 || "$1" != "public" && "$1" != "admin" ]]; then
	printf 'Usage: %s public|admin artefact [artefact...]\n' "$(basename "$0")" >&2
	exit 2
fi

MODE="$1"
shift
STRINGS_BIN="$(command -v strings || true)"
if [[ -z "$STRINGS_BIN" ]]; then
	printf 'Commande strings introuvable.\n' >&2
	exit 2
fi

for artifact in "$@"; do
	if [[ ! -s "$artifact" ]]; then
		printf 'Artefact absent ou vide : %s\n' "$artifact" >&2
		exit 1
	fi
	paths="$($STRINGS_BIN -a "$artifact" | grep -E 'res://admin_panel\.gd|admin_panel\.gdc|res://platform/admin_access\.gd|platform/admin_access\.gdc' || true)"
	preview_paths="$($STRINGS_BIN -a "$artifact" | grep -E 'store_capture_plan\.tsv|build-store-previews/PREVIEW_ONLY' || true)"
	device_qa_paths="$($STRINGS_BIN -a "$artifact" | grep -E 'qa/ios_device_matrix\.tsv|ios_device_matrix\.tsv|ios-device-qa\.sh' || true)"
	desktop_qa_paths="$($STRINGS_BIN -a "$artifact" | grep -E 'qa/desktop_native_matrix\.tsv|desktop_native_matrix\.tsv|linux_native_smoke\.sh|macos_native_capture\.sh' || true)"
	if [[ -n "$preview_paths" ]]; then
		printf 'Ressource de répétition boutique détectée dans %s :\n%s\n' "$artifact" "$preview_paths" >&2
		exit 1
	fi
	printf 'PREVIEW-STRIP OK : %s\n' "$artifact"
	if [[ -n "$device_qa_paths" ]]; then
		printf 'Matrice QA appareil détectée dans %s :\n%s\n' "$artifact" "$device_qa_paths" >&2
		exit 1
	fi
	printf 'DEVICE-QA-STRIP OK : %s\n' "$artifact"
	if [[ -n "$desktop_qa_paths" ]]; then
		printf 'Ressource QA desktop détectée dans %s :\n%s\n' "$artifact" "$desktop_qa_paths" >&2
		exit 1
	fi
	printf 'DESKTOP-QA-STRIP OK : %s\n' "$artifact"
	if [[ "$MODE" == "public" ]]; then
		if [[ -n "$paths" ]]; then
			printf 'Ressource admin détectée dans le paquet public %s :\n%s\n' "$artifact" "$paths" >&2
			exit 1
		fi
		printf 'ADMIN-STRIP OK public : %s\n' "$artifact"
	else
		if ! grep -Eq 'admin_panel\.gd|admin_panel\.gdc' <<<"$paths"; then
			printf 'Panneau admin absent du paquet développeur : %s\n' "$artifact" >&2
			exit 1
		fi
		if ! grep -Eq 'admin_access\.gd|admin_access\.gdc' <<<"$paths"; then
			printf 'Garde admin absent du paquet développeur : %s\n' "$artifact" >&2
			exit 1
		fi
		printf 'ADMIN-INCLUDE OK développeur : %s\n' "$artifact"
	fi
done
