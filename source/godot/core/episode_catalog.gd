## Catalogue public des campagnes Ricochey.
##
## Un épisode est un pack FIXE de 50 stages : la génération sert de matière
## première, puis David le retravaille et le valide manuellement avant publication.
## Le mode Infini reste séparé et procédural pendant la partie.
class_name EpisodeCatalog
extends RefCounted

const EpisodeOneLevels := preload("res://core/official_levels.gd")

const PACK_SIZE := 50
const EPISODE_IDS := ["episode1", "episode2", "episode3"]
const TITLE_SELECTIONS := ["episode1", "episode2", "episode3", "infinite"]

# `generated` reste l'identifiant de persistance de l'Épisode 1 afin de ne pas
# perdre les records, médailles et checkpoints déjà présents sur les appareils.
const EPISODE_ONE_RUNTIME_MODE := "generated"

const CATALOG := [
	{
		"id": "episode1",
		"number": 1,
		"label": "EPISODE 1",
		"available": true,
		"pack_size": PACK_SIZE,
		"runtime_mode": EPISODE_ONE_RUNTIME_MODE,
		"workflow": "generated_then_hand_tuned",
	},
	{
		"id": "episode2",
		"number": 2,
		"label": "EPISODE 2",
		"available": false,
		"pack_size": PACK_SIZE,
		"runtime_mode": "",
		"workflow": "generated_then_hand_tuned",
	},
	{
		"id": "episode3",
		"number": 3,
		"label": "EPISODE 3",
		"available": false,
		"pack_size": PACK_SIZE,
		"runtime_mode": "",
		"workflow": "generated_then_hand_tuned",
	},
]


static func entries() -> Array:
	return CATALOG.duplicate(true)


static func entry(episode_id: String) -> Dictionary:
	for raw in CATALOG:
		if raw is Dictionary and String((raw as Dictionary).get("id", "")) == episode_id:
			var out := (raw as Dictionary).duplicate(true)
			if episode_id == "episode1":
				out["revision"] = EpisodeOneLevels.TUNING_REVISION
			return out
	return {}


static func normalize_selection(value: String) -> String:
	if value in TITLE_SELECTIONS:
		return value
	# Migration d'anciens noms de menu, jamais réaffichés au joueur.
	if value in ["official", "generated", "personal"]:
		return "episode1"
	return "episode1"


static func is_episode(selection: String) -> bool:
	return selection in EPISODE_IDS


static func is_available(selection: String) -> bool:
	if selection == "infinite":
		return true
	return bool(entry(selection).get("available", false))


static func runtime_mode(selection: String) -> String:
	if selection == "infinite":
		return "infinite"
	return String(entry(selection).get("runtime_mode", ""))


static func selection_for_runtime_mode(mode: String) -> String:
	if mode == "infinite":
		return "infinite"
	if mode in [EPISODE_ONE_RUNTIME_MODE, "official"]:
		return "episode1"
	return "episode1"


static func pack(episode_id: String) -> Dictionary:
	if episode_id == "episode1":
		return EpisodeOneLevels.pack()
	return {}


static func public_mode_label(mode: String) -> String:
	return String({
		"official": "EPISODE 1",
		"generated": "EPISODE 1",
		"infinite": "INFINI",
		"personal": "ATELIER",
		"daily": "DEFI",
	}.get(mode, "EPISODE 1"))


static func data_mode(mode: String) -> String:
	return String({
		"official": "episode1",
		"generated": "episode1",
		"infinite": "infinite",
		"personal": "personal",
		"daily": "daily",
	}.get(mode, "episode1"))


static func unavailable_message(selection: String) -> String:
	var data := entry(selection)
	return "%s EN PREPARATION" % String(data.get("label", "EPISODE"))
