## Test HEADLESS ÉTENDU : empreinte du chunk couvrant les CHAMPS GAMEPLAY que le golden TS
## (test_level.gd / level_ref.json) ignore : brickWall, brickTotal, wallGroup (obstacles), label en
## valeur, kind "multi" et sa grille, cleared. Ces champs pilotent _hit_brick_wall / _collide_gates :
## une régression silencieuse dessus pouvait passer.
##
## La source TS d'origine étant absente du paquet, ce golden est AUTO-CALIBRÉ sur le code Godot
## courant (tests/regen_golden_ext.gd) — contrairement à level_ref.json qui est gelé cross-TS.
## On l'utilise comme garde-fou de RÉGRESSION Godot-à-Godot (et non de conformité TS).
## Lancer : Godot --headless --path . --script res://tests/test_level_ext.gd
extends SceneTree

const Level := preload("res://core/level.gd")
const RNG := preload("res://core/rng.gd")
const C := preload("res://core/constants.gd")

const REF_PATH := "res://tests/level_ref_ext.json"
## Mêmes paires (s, seed) que test_level.gd/level_ref.json → couverture IDENTIQUE des 58 chunks.
const STAGES := [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 19, 20, 29, 30, 39, 40, 49, 50, 59, 60, 69, 70, 79, 80, 89, 90, 99]
const SEEDS := [0, 3869476307]   # seed "" (=0) et seed "RICOCHEY"
const PAIRS := [
	[0, 0], [1, 0], [2, 0], [3, 0], [4, 0], [5, 0], [6, 0], [7, 0], [8, 0], [9, 0], [10, 0], [11, 0],
	[19, 0], [20, 0], [29, 0], [30, 0], [39, 0], [40, 0], [49, 0], [50, 0], [59, 0], [60, 0], [69, 0], [70, 0],
	[79, 0], [80, 0], [89, 0], [90, 0], [99, 0],
	[0, 3869476307], [1, 3869476307], [2, 3869476307], [3, 3869476307], [4, 3869476307], [5, 3869476307],
	[6, 3869476307], [7, 3869476307], [8, 3869476307], [9, 3869476307], [10, 3869476307], [11, 3869476307],
	[19, 3869476307], [20, 3869476307], [29, 3869476307], [30, 3869476307], [39, 3869476307], [40, 3869476307],
	[49, 3869476307], [50, 3869476307], [59, 3869476307], [60, 3869476307], [69, 3869476307], [70, 3869476307],
	[79, 3869476307], [80, 3869476307], [89, 3869476307], [90, 3869476307], [99, 3869476307],
]

## Empreinte ÉTENDUE : champs gameplay ignorés par test_level._fp.
static func _fp_ext(c: Dictionary) -> Array:
	var out := []
	for g in c["gates"]:
		# brickWall : id du groupe forçant (null→-1), brickTotal (0 si n/a), cleared (runtime=false à la gen)
		out.append_array([
			_nvi(g.get("brickWall")), int(g.get("brickTotal", 0)),
			1.0 if g.get("cleared", false) else 0.0,
			_lv(g.get("label")), 1.0 if g.get("kind") == "multi" else 0.0,
			int(g.get("gridCols", 0)), int(g.get("gridRows", 0)),
		])
	for o in c["obstacles"]:
		out.append_array([_nvi(o.get("wallGroup"))])
	return out

static func _nvi(v) -> float:
	return -1.0 if v == null else float(v)
static func _lv(v) -> String:
	return "" if v == null else String(v)

func _initialize() -> void:
	var f := FileAccess.open(REF_PATH, FileAccess.READ)
	if f == null:
		printerr("❌ level_ref_ext.json introuvable — lance tests/regen_golden_ext.gd d'abord")
		quit(1)
		return
	var data: Dictionary = JSON.parse_string(f.get_as_text())
	f.close()
	var cases: Array = data["cases"]
	var ok := true
	var checked := 0
	var nums := 0
	for case in cases:
		var s: int = int(case["s"])
		var seed: int = int(case["seed"])
		var ref: Array = case["fp"]
		var got: Array = _fp_ext(Level.gen_chunk(s, seed))
		checked += 1
		if got.size() != ref.size():
			ok = false
			printerr("s=%d seed=%d : taille empreinte ext %d != %d" % [s, seed, got.size(), ref.size()])
			continue
		for i in ref.size():
			nums += 1
			var rv = ref[i]
			var gv = got[i]
			# label = String ; autres = float (tol 1e-9 : valeurs entières/discrètes, pas d'arrondi)
			var same: bool
			if typeof(rv) == TYPE_STRING:
				same = String(rv) == String(gv)
			else:
				same = abs(float(rv) - float(gv)) <= 1e-9
			if not same:
				ok = false
				printerr("s=%d seed=%d : champ ext #%d = %s, attendu %s" % [s, seed, i, str(gv), str(rv)])
				break
	if ok:
		print("✅ LEVEL-EXT GODOT OK (%d chunks, %d valeurs gameplay étendues, regression-safe)" % [checked, nums])
	else:
		printerr("❌ LEVEL-EXT MISMATCH")
	quit(0 if ok else 1)
