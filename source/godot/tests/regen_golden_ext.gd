## RE-CALAGE du golden ÉTENDU (tests/level_ref_ext.json) sur le code Godot COURANT.
## À lancer après un changement DÉLIBÉRÉ de la génération (ex : nouveau type de mur/obstacle).
## Le déterminisme reste garanti (même graine = même niveau) ; on re-cale la référence Godot-à-Godot
## (la conformité TS, elle, reste gardée par level_ref.json / test_level.gd, gelé).
## Lancer : Godot --headless --path . --script res://tests/regen_golden_ext.gd
extends SceneTree

const Level := preload("res://core/level.gd")
const TL := preload("res://tests/test_level_ext.gd")

func _initialize() -> void:
	var cases: Array = []
	for pair in TL.PAIRS:
		var s: int = int(pair[0])
		var seed: int = int(pair[1])
		cases.append({"s": s, "seed": seed, "fp": TL._fp_ext(Level.gen_chunk(s, seed))})
	var w := FileAccess.open("res://tests/level_ref_ext.json", FileAccess.WRITE)
	w.store_string(JSON.stringify({"cases": cases}, "  "))
	w.close()
	print("✅ REGEN-EXT OK : %d cas re-calés (golden Godot-courant étendu)" % cases.size())
	quit()
