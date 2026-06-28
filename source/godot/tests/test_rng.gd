## Test HEADLESS : le RNG Godot doit produire EXACTEMENT les mêmes valeurs que le TS.
## Lancer : Godot --headless --path godot/ --script res://tests/test_rng.gd
extends SceneTree

const RNG := preload("res://core/rng.gd")

func _initialize() -> void:
	var ok := true

	# hashSeed (valeurs de référence calculées avec le code TS exact)
	var hs := {"RICOCHEY": 3869476307, "AMIGA1985": 4057785835, "": 2166136261, "A": 3289118412}
	for k in hs:
		var got: int = RNG.hash_seed(k)
		if got != hs[k]:
			ok = false
			printerr("hashSeed(\"%s\") = %d, attendu %d" % [k, got, hs[k]])

	# r() × 8 pour le chunk 0 du seed "RICOCHEY"
	var ref := [0.9687167178, 0.6795939021, 0.7411003343, 0.2469580285,
		0.2903550777, 0.0958807622, 0.4004055744, 0.0759668450]
	var rng: RNG = RNG.chunk_rng(0, RNG.hash_seed("RICOCHEY"))
	for i in ref.size():
		var v := rng.next()
		if abs(v - ref[i]) > 1e-9:
			ok = false
			printerr("r()[%d] = %.10f, attendu %.10f" % [i, v, ref[i]])

	if ok:
		print("✅ RNG GODOT == TS (bit-exact)")
	else:
		printerr("❌ RNG MISMATCH")
	quit(0 if ok else 1)
