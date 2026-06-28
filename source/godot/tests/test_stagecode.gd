## Test HEADLESS : core/stagecode.gd doit produire EXACTEMENT les mêmes codes que le TS (stagecode.ts).
## (a) encode(seed,index) == code (égalité de String exacte) pour chaque cas de référence.
## (b) ROUNDTRIP : decode(seed, encode(seed,i)) == i.
## (c) un code invalide renvoie -1 (sentinelle "null").
## Lancer : Godot --headless --path . --script res://tests/test_stagecode.gd
extends SceneTree

const StageCode := preload("res://core/stagecode.gd")

func _initialize() -> void:
	var ok := true
	var f := FileAccess.open("res://tests/stagecode_ref.json", FileAccess.READ)
	if f == null:
		printerr("❌ stagecode_ref.json introuvable")
		quit(1)
		return
	var data: Dictionary = JSON.parse_string(f.get_as_text())
	f.close()
	var cases: Array = data["cases"]
	var checked := 0

	# (a) encode == code  &  (b) roundtrip
	for case in cases:
		var seed: int = int(case["seed"])
		var index: int = int(case["index"])
		var ref_code: String = case["code"]
		checked += 1

		var got_code: String = StageCode.encode(seed, index)
		if got_code != ref_code:
			ok = false
			printerr("ENCODE seed=%d index=%d : code=%s, attendu %s" % [seed, index, got_code, ref_code])
			continue

		var back: int = StageCode.decode(seed, ref_code)
		if back != index:
			ok = false
			printerr("ROUNDTRIP seed=%d index=%d : decode(%s)=%d, attendu %d" % [seed, index, ref_code, back, index])

	# (c) codes invalides -> -1
	var seed0: int = int(cases[0]["seed"]) if cases.size() > 0 else 0
	var valid0: String = cases[0]["code"] if cases.size() > 0 else "0000000"
	# c1 : caractère hors base36 dès le début => parse NaN.
	if StageCode.decode(seed0, "------") != -1:
		ok = false
		printerr("INVALID c1 : '------' aurait dû renvoyer -1 (got %d)" % StageCode.decode(seed0, "------"))
	# c2 : préfixe valide tronqué par un '!' => échec d'intégrité (re-encode != norm).
	if StageCode.decode(seed0, valid0.substr(0, 5) + "!!") != -1:
		ok = false
		printerr("INVALID c2 : code tronqué aurait dû renvoyer -1")
	# c3 : code valide avec un caractère altéré => échec d'intégrité (sauf collision, exclue ici).
	var tampered := valid0.substr(0, 6) + ("0" if valid0[6] != "0" else "1")
	if tampered != valid0 and StageCode.decode(seed0, tampered) == int(cases[0]["index"]):
		ok = false
		printerr("INVALID c3 : code altéré '%s' a été accepté comme valide" % tampered)

	if ok:
		print("✅ STAGECODE GODOT == TS (%d codes, encode + roundtrip + invalides bit-exact)" % checked)
	else:
		printerr("❌ STAGECODE MISMATCH")
	quit(0 if ok else 1)
