extends SceneTree
const C := preload("res://core/constants.gd")
func _initialize() -> void:
	var ok := true
	# valeurs croisées avec le TS
	if C.STAGE_SPAN != 14400.0: ok = false; printerr("STAGE_SPAN")
	if C.PADDLE_W != 210.0 or C.PADDLE_H != 210.0: ok = false; printerr("PADDLE_SIZE")
	if C.stage_time_budget(1) != 140.0: ok = false; printerr("budget(1)")
	if C.stage_time_budget(9) != 135.0: ok = false; printerr("budget(9)=%f" % C.stage_time_budget(9))
	C.set_world_mode(false, 2.1) # paysage
	if C.HALF_W != 546 or C.HALF_H != 260: ok = false; printerr("wide HALF_W=%d HALF_H=%d" % [C.HALF_W, C.HALF_H])
	C.set_world_mode(true)
	if C.HALF_W != 360 or C.HALF_H != 480: ok = false; printerr("portrait")
	if C.THEMES.size() != 12 or C.ACCENTS.size() != 12: ok = false; printerr("palettes")
	print("✅ CONSTANTS OK" if ok else "❌ CONSTANTS FAIL")
	quit(0 if ok else 1)
