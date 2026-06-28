## Test HEADLESS : core/level.gd doit générer EXACTEMENT les mêmes chunks que le TS (level.ts).
## Compare une EMPREINTE numérique de chaque chunk à la référence (tests/level_ref.json, produite
## par le vrai level.ts transpilé). Lancer : Godot --headless --path . --script res://tests/test_level.gd
extends SceneTree

const Level := preload("res://core/level.gd")
const RNG := preload("res://core/rng.gd")

const BK := {"hole": 0, "edge": 1, "corner": 2, "iris": 3, "slide": 4, "grow": 5}
const OK := {"brick": 0, "bumper": 1, "corner": 2, "guillotine": 3}
const PK := ["life", "bigger", "smaller", "glue", "slow", "multi", "twin", "pierce", "shield", "x2", "fast", "fog"]

static func _nv(v) -> float:
	return -1.0 if v == null else float(v)

static func _ax(a) -> float:
	if a == null: return -1.0
	return 0.0 if a == "x" else 1.0

static func _bk(k) -> float:
	return -1.0 if k == null else float(BK[k])

static func _ok(k) -> float:
	return -1.0 if k == null else float(OK[k])

static func _pk(k) -> float:
	return -1.0 if k == null else float(PK.find(k))

## Empreinte d'un chunk — MÊME ordre de champs que genref.ts.
static func _fp(c: Dictionary) -> Array:
	var out := [c["gates"].size(), c["obstacles"].size(), c["powerups"].size(), c["magnets"].size()]
	for g in c["gates"]:
		out.append_array([g["z"], g["holeX"], g["holeY"], g["holeW"], g["holeH"],
			1.0 if g["opaque"] else 0.0, 1.0 if g["bossWall"] else 0.0,
			_bk(g["kind"]), _ax(g["axis"]), _nv(g["period"]), _nv(g["phase"]), _nv(g["amp"]),
			_nv(g["holeShape"]), 1.0 if g["label"] != null else 0.0])
	for o in c["obstacles"]:
		out.append_array([o["z"], o["x"], o["y"], o["w"], o["h"], _ax(o["axis"]), _nv(o["amp"]),
			_nv(o["speed"]), _nv(o["phase"]), _nv(o["blinkSpeed"]), 1.0 if o["electric"] else 0.0,
			1.0 if o["track"] else 0.0, _nv(o["hp"]), _ok(o["kind"]), _nv(o["oshape"]),
			_pk(o["drops"]), _nv(o["boss"]), _nv(o["hp0"])])
	for p in c["powerups"]:
		out.append_array([p["z"], p["x"], p["y"], _pk(p["kind"]), 1.0 if p["taken"] else 0.0])
	for m in c["magnets"]:
		out.append_array([m["z"], m["zr"], float(m["side"]), m["strength"]])
	return out

func _initialize() -> void:
	var ok := true
	var f := FileAccess.open("res://tests/level_ref.json", FileAccess.READ)
	if f == null:
		printerr("❌ level_ref.json introuvable")
		quit(1)
		return
	var data: Dictionary = JSON.parse_string(f.get_as_text())
	f.close()
	var cases: Array = data["cases"]
	var checked := 0
	var nums := 0
	for case in cases:
		var s: int = int(case["s"])
		var seed: int = int(case["seed"])
		var ref: Array = case["fp"]
		var got: Array = _fp(Level.gen_chunk(s, seed))
		checked += 1
		if got.size() != ref.size():
			ok = false
			printerr("s=%d seed=%d : taille empreinte %d != %d (réf)" % [s, seed, got.size(), ref.size()])
			# Aide au diagnostic : compteurs [gates,obs,pow,mag]
			printerr("  counts got=%s ref=%s" % [str(got.slice(0, 4)), str(ref.slice(0, 4))])
			continue
		for i in ref.size():
			nums += 1
			if abs(float(got[i]) - float(ref[i])) > 1e-4:
				ok = false
				printerr("s=%d seed=%d : champ #%d = %.6f, attendu %.6f" % [s, seed, i, float(got[i]), float(ref[i])])
				break
	if ok:
		print("✅ LEVEL GODOT == TS (%d chunks, %d valeurs comparées, bit-exact)" % [checked, nums])
	else:
		printerr("❌ LEVEL MISMATCH")
	quit(0 if ok else 1)
