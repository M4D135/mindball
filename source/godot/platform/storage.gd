## Storage.gd — couche de PERSISTANCE disque du profil (remplace storage.ts du web).
##
## Côté web : localStorage (synchrone) + miroir natif iOS. Côté Godot : un unique
## fichier JSON sous `user://` (équivalent multiplateforme, non purgé). Le MODÈLE
## (champs/défauts/sanitisation) vit dans core/progression.gd ; ici on ne fait QUE
## lire/écrire le Dictionary sur disque, de façon ROBUSTE :
##   - fichier absent / illisible / JSON invalide / contenu non-objet
##     -> on retombe TOUJOURS sur un profil valide (Progression.default_profile()),
##        JAMAIS d'exception, jamais de crash.
##   - écriture ATOMIQUE : on écrit dans un .tmp puis on rename par-dessus la cible,
##     pour ne jamais laisser un fichier à moitié écrit (crash / coupure en plein save).
##
## API publique (câblage main.gd) :
##   Storage.load_profile() -> Dictionary           # profil valide garanti
##   Storage.save_profile(p) -> bool                 # true si écrit sur disque
##   Storage.clear()                                  # supprime la sauvegarde
## Le paramètre `path` optionnel sert aux tests (isolation) ; main.gd n'y touche pas.
##
## ⚠️ "warnings = errors" : JSON.parse_string() renvoie un Variant -> on le type
## explicitement (jamais `:=` sur Variant), cf rng.gd / progression.gd.
class_name Storage
extends RefCounted

const Progression := preload("res://core/progression.gd")

## Emplacement canonique de la sauvegarde (résolu en chemin OS sous user://).
const PATH := "user://ricochey_profile.json"

# =====================================================================
#  Lecture
# =====================================================================

## Lit le profil depuis le disque et renvoie TOUJOURS un Dictionary valide.
## Absent / illisible / JSON cassé / non-objet -> Progression.default_profile().
## Jamais d'exception.
static func load_profile(path: String = PATH) -> Dictionary:
	# Tente le fichier PRINCIPAL ; s'il est absent/illisible/corrompu (pas un objet JSON),
	# on bascule sur le BACKUP `.bak` (dernier profil validé) avant de retomber sur le défaut.
	# Évite d'écraser une vraie progression par un profil neuf après une corruption.
	var main = _try_load_object(path)
	if main != null:
		return Progression.from_dict(main)
	var bak = _try_load_object(path + ".bak")
	if bak != null:
		return Progression.from_dict(bak)
	return Progression.default_profile()

## Lit un OBJET JSON depuis `path`, ou null si absent / illisible / JSON non-objet.
static func _try_load_object(path: String) -> Variant:
	if not FileAccess.file_exists(path):
		return null
	var f: FileAccess = FileAccess.open(path, FileAccess.READ)
	if f == null:
		return null
	var text := f.get_as_text()
	f.close()
	var parsed: Variant = JSON.parse_string(text)
	if parsed is Dictionary:
		return parsed
	return null

# =====================================================================
#  Écriture atomique
# =====================================================================

## Sérialise Progression.to_dict(p) en JSON et l'écrit ATOMIQUEMENT (.tmp + rename).
## Renvoie true seulement si le fichier final a bien été posé sur disque.
static func save_profile(p: Dictionary, path: String = PATH) -> bool:
	var snap := Progression.to_dict(p)
	var text := JSON.stringify(snap)
	var tmp_path := path + ".tmp"

	var f: FileAccess = FileAccess.open(tmp_path, FileAccess.WRITE)
	if f == null:
		return false
	f.store_string(text)
	f.close()  # flush + ferme avant le rename

	var da: DirAccess = DirAccess.open(path.get_base_dir())
	if da == null:
		return false
	# rename écrase la cible existante -> remplacement atomique de l'ancien profil.
	var err := da.rename(tmp_path, path)
	if err != OK:
		return false
	# BACKUP best-effort : copie du profil tout juste validé (dernier-bon-connu),
	# pour récupérer si le fichier principal se corrompt plus tard (cf load_profile).
	var bf: FileAccess = FileAccess.open(path + ".bak", FileAccess.WRITE)
	if bf != null:
		bf.store_string(text)
		bf.close()
	return true

# =====================================================================
#  Suppression
# =====================================================================

## Supprime la sauvegarde (et un éventuel .tmp orphelin). No-op si absent.
static func clear(path: String = PATH) -> void:
	if FileAccess.file_exists(path):
		DirAccess.remove_absolute(path)
	var tmp_path := path + ".tmp"
	if FileAccess.file_exists(tmp_path):
		DirAccess.remove_absolute(tmp_path)
	var bak_path := path + ".bak"
	if FileAccess.file_exists(bak_path):
		DirAccess.remove_absolute(bak_path)
