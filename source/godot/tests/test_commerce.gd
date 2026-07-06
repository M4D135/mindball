extends SceneTree

const Commerce := preload("res://platform/commerce.gd")

const TEST_PATH := "user://test_ricochey_entitlements.json"

var _ok := true

func _check(cond: bool, msg: String) -> void:
	if not cond:
		_ok = false
		printerr("  FAIL " + msg)

func _initialize() -> void:
	var c := Commerce.new()
	c.clear_state(TEST_PATH)
	c.setup(["--store-dev-unlock"], TEST_PATH)
	_check(not c.has_full_game(), "default full game locked")
	_check(not c.has_level_editor(), "default editor locked")
	_check(c.uses_demo_pack("generated"), "generated uses demo while locked")
	var pack := {"title": "Pack", "levels": [1, 2, 3, 4, 5, 6, 7]}
	var demo := c.demo_pack(pack, "Demo")
	_check(demo["levels"].size() == Commerce.FREE_STAGE_COUNT, "demo pack is capped")
	_check(pack["levels"].size() == 7, "source pack untouched")
	_check(not c.mode_is_startable("infinite"), "infinite locked")
	_check(not c.mode_is_startable("personal"), "personal locked")
	_check(c.purchase_product(Commerce.PRODUCT_FULL_GAME), "dev full game purchase succeeds")
	_check(c.has_full_game(), "full game unlocked")
	_check(not c.uses_demo_pack("official"), "official no demo after unlock")
	_check(c.mode_is_startable("infinite"), "infinite unlocked")
	var c2 := Commerce.new()
	c2.setup([], TEST_PATH)
	_check(c2.has_full_game(), "full game persisted")
	_check(not c2.has_level_editor(), "editor still locked")
	c2.dev_unlock_enabled = false
	_check(not c2.purchase_product(Commerce.PRODUCT_LEVEL_EDITOR), "release/no-native purchase does not grant")
	_check(not c2.has_level_editor(), "release/no-native editor remains locked")
	c2.dev_unlock_enabled = true
	_check(c2.purchase_product(Commerce.PRODUCT_LEVEL_EDITOR), "dev editor purchase succeeds")
	_check(c2.has_level_editor(), "editor unlocked")
	c2.clear_state(TEST_PATH)
	if _ok:
		print("OK COMMERCE")
		print("✅ COMMERCE")
	else:
		printerr("❌ COMMERCE")
	quit(0 if _ok else 1)
