## Catalogue public : trois packs fixes de 50 stages et un Infini procédural.
extends SceneTree

const EpisodeCatalog := preload("res://core/episode_catalog.gd")

var _ok := true


func _check(condition: bool, message: String) -> void:
	if not condition:
		_ok = false
		printerr("  FAIL " + message)


func _initialize() -> void:
	var entries := EpisodeCatalog.entries()
	_check(entries.size() == 3, "trois épisodes catalogués")
	for index in range(entries.size()):
		var episode: Dictionary = entries[index]
		_check(String(episode.get("id", "")) == "episode%d" % (index + 1), "identifiant épisode stable")
		_check(int(episode.get("number", 0)) == index + 1, "numéro épisode stable")
		_check(int(episode.get("pack_size", 0)) == 50, "pack limité à 50 stages")
		_check(String(episode.get("workflow", "")) == "generated_then_hand_tuned", "workflow génération puis retouche manuelle")

	_check(EpisodeCatalog.is_available("episode1"), "Épisode 1 disponible")
	_check(not EpisodeCatalog.is_available("episode2") and not EpisodeCatalog.is_available("episode3"), "Épisodes futurs fermés sans faux contenu")
	_check(EpisodeCatalog.runtime_mode("episode1") == "generated", "ancien identifiant interne conservé pour les sauvegardes")
	_check(EpisodeCatalog.runtime_mode("episode2") == "" and EpisodeCatalog.runtime_mode("episode3") == "", "épisodes non validés non lançables")
	_check(EpisodeCatalog.runtime_mode("infinite") == "infinite", "Infini reste procédural")
	_check(EpisodeCatalog.normalize_selection("official") == "episode1" and EpisodeCatalog.normalize_selection("generated") == "episode1", "anciens noms migrés sans réapparaitre")
	_check(EpisodeCatalog.public_mode_label("generated") == "EPISODE 1", "libellé public Épisode 1")
	_check(EpisodeCatalog.data_mode("generated") == "episode1", "export local sans ancien nom")

	var pack := EpisodeCatalog.pack("episode1")
	var levels: Array = pack.get("levels", [])
	_check(String(pack.get("title", "")) == "Ricochey Episode 1", "titre public du pack")
	_check(levels.size() == 50, "Épisode 1 contient 50 stages")
	if levels.size() == 50:
		_check(String((levels[0] as Dictionary).get("name", "")) == "EPISODE 1 - STAGE 01", "premier stage renommé")
		_check(String((levels[49] as Dictionary).get("name", "")) == "EPISODE 1 - STAGE 50", "dernier stage renommé")
	_check(EpisodeCatalog.pack("episode2").is_empty() and EpisodeCatalog.pack("episode3").is_empty(), "aucun pack placeholder dupliqué")

	print("✅ EPISODES: 3×50 fixes + Infini procédural" if _ok else "❌ EPISODES")
	quit(0 if _ok else 1)
