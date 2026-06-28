## RE-CALAGE du golden (tests/level_ref.json) sur le code COURANT — à lancer après un changement
## DÉLIBÉRÉ de la génération (ex : STAGE_SPAN). Réutilise EXACTEMENT l'empreinte du test (_fp) et garde
## les mêmes paires (s, seed). Le déterminisme reste garanti (même graine = même niveau), on re-cale juste
## la référence puisque la source TS d'origine n'existe plus et qu'on personnalise le jeu.
## Lancer : Godot --headless --path . --script res://tests/regen_golden.gd
extends SceneTree

const Level := preload("res://core/level.gd")
const TL := preload("res://tests/test_level.gd")
const C := preload("res://core/constants.gd")

func _initialize() -> void:
	var f := FileAccess.open("res://tests/level_ref.json", FileAccess.READ)
	if f == null:
		printerr("❌ level_ref.json introuvable")
		quit(1)
		return
	var data: Dictionary = JSON.parse_string(f.get_as_text())
	f.close()
	var cases: Array = data["cases"]
	for case in cases:
		var s: int = int(case["s"])
		var seed: int = int(case["seed"])
		case["fp"] = TL._fp(Level.gen_chunk(s, seed))
	var w := FileAccess.open("res://tests/level_ref.json", FileAccess.WRITE)
	w.store_string(JSON.stringify(data))
	w.close()
	print("✅ REGEN OK : %d cas re-calés (STAGE_SPAN=%.0f)" % [cases.size(), C.STAGE_SPAN])
	quit()
