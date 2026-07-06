## RicocheyCommerce -- entitlements, products, ads/store bridge facade.
##
## Native StoreKit/AdMob plugins plug in here. Until then, release builds do not
## grant purchases locally. Dev unlock is only available in debug or with
## --store-dev-unlock so an App Store build cannot silently unlock paid content.
class_name RicocheyCommerce
extends RefCounted

const PATH := "user://ricochey_entitlements.json"
const FREE_STAGE_COUNT := 5

const PRODUCT_FULL_GAME := "com.m4d135.ricochey.full_game"
const PRODUCT_LEVEL_EDITOR := "com.m4d135.ricochey.level_editor"

const ENTITLEMENT_FULL_GAME := "full_game"
const ENTITLEMENT_LEVEL_EDITOR := "level_editor"

var full_game_unlocked := false
var level_editor_unlocked := false
var remove_ads := false
var last_message := ""
var dev_unlock_enabled := false

var _path := PATH

static func default_state() -> Dictionary:
	return {
		"v": 1,
		"full_game": false,
		"level_editor": false,
		"remove_ads": false,
		"updated_ms": 0,
	}

static func normalize_state(raw: Variant) -> Dictionary:
	var p: Dictionary = raw if raw is Dictionary else {}
	var full := p.has("full_game") and p["full_game"] is bool and bool(p["full_game"])
	var editor := p.has("level_editor") and p["level_editor"] is bool and bool(p["level_editor"])
	var no_ads := p.has("remove_ads") and p["remove_ads"] is bool and bool(p["remove_ads"])
	return {
		"v": 1,
		"full_game": full,
		"level_editor": editor,
		"remove_ads": no_ads or full,
		"updated_ms": _safe_int(p.get("updated_ms", 0)),
	}

static func _safe_int(v: Variant) -> int:
	match typeof(v):
		TYPE_INT:
			return int(v)
		TYPE_FLOAT:
			return int(v)
		TYPE_STRING, TYPE_STRING_NAME:
			var s := String(v).strip_edges()
			return s.to_int() if s.is_valid_int() else 0
	return 0

func setup(args: Array = [], path: String = PATH) -> void:
	_path = path
	dev_unlock_enabled = OS.has_feature("debug") or args.has("--store-dev-unlock")
	load_state()

func set_storage_path(path: String) -> void:
	_path = path

func load_state(path: String = "") -> Dictionary:
	if path != "":
		_path = path
	var state := default_state()
	if FileAccess.file_exists(_path):
		var f := FileAccess.open(_path, FileAccess.READ)
		if f != null:
			var parsed: Variant = JSON.parse_string(f.get_as_text())
			f.close()
			state = normalize_state(parsed)
	_apply_state(state)
	return state

func save_state(path: String = "") -> bool:
	if path != "":
		_path = path
	var state := _state_dict()
	var text := JSON.stringify(state)
	var tmp_path := _path + ".tmp"
	var f := FileAccess.open(tmp_path, FileAccess.WRITE)
	if f == null:
		last_message = "Sauvegarde boutique impossible"
		return false
	f.store_string(text)
	f.close()
	var da := DirAccess.open(_path.get_base_dir())
	if da == null:
		last_message = "Dossier boutique inaccessible"
		return false
	var err := da.rename(tmp_path, _path)
	if err != OK:
		last_message = "Sauvegarde boutique refusee"
		return false
	return true

func clear_state(path: String = "") -> void:
	if path != "":
		_path = path
	if FileAccess.file_exists(_path):
		DirAccess.remove_absolute(_path)
	if FileAccess.file_exists(_path + ".tmp"):
		DirAccess.remove_absolute(_path + ".tmp")
	_apply_state(default_state())

func has_full_game() -> bool:
	return full_game_unlocked

func has_level_editor() -> bool:
	return level_editor_unlocked

func paid_ads_disabled() -> bool:
	return remove_ads or full_game_unlocked

func product_for_entitlement(entitlement: String) -> String:
	match entitlement:
		ENTITLEMENT_FULL_GAME:
			return PRODUCT_FULL_GAME
		ENTITLEMENT_LEVEL_EDITOR:
			return PRODUCT_LEVEL_EDITOR
	return ""

func required_entitlement_for_mode(mode: String) -> String:
	if mode == "infinite":
		return "" if has_full_game() else ENTITLEMENT_FULL_GAME
	if mode == "personal":
		return "" if has_level_editor() else ENTITLEMENT_LEVEL_EDITOR
	return ""

func mode_is_startable(mode: String) -> bool:
	return required_entitlement_for_mode(mode) == ""

func uses_demo_pack(mode: String) -> bool:
	return not has_full_game() and (mode == "official" or mode == "generated")

func demo_pack(pack: Dictionary, title: String = "Ricochey Demo") -> Dictionary:
	var out := pack.duplicate(true)
	var levels: Array = []
	if out.has("levels") and out["levels"] is Array:
		var src: Array = out["levels"]
		for i in range(mini(FREE_STAGE_COUNT, src.size())):
			levels.append(src[i])
	out["title"] = title
	out["levels"] = levels
	return out

func purchase_product(product_id: String) -> bool:
	if _send_native_purchase(product_id):
		return false
	if dev_unlock_enabled:
		_grant_product(product_id)
		last_message = "Achat dev valide"
		return true
	last_message = "StoreKit natif non branche"
	return false

func restore_purchases() -> bool:
	if _send_native_restore():
		return true
	load_state()
	last_message = "Restauration locale terminee" if dev_unlock_enabled else "Restore StoreKit non branche"
	return dev_unlock_enabled

func grant_from_native(product_id: String) -> bool:
	_grant_product(product_id)
	last_message = "Achat restaure"
	return true

func should_show_interstitial() -> bool:
	return not paid_ads_disabled() and _native_ads_available()

func note_gameover() -> bool:
	if should_show_interstitial():
		last_message = "Pub interstitielle demandee"
		return _call_native_ad("show_interstitial")
	return false

func _state_dict() -> Dictionary:
	return {
		"v": 1,
		"full_game": full_game_unlocked,
		"level_editor": level_editor_unlocked,
		"remove_ads": paid_ads_disabled(),
		"updated_ms": Time.get_ticks_msec(),
	}

func _apply_state(state: Dictionary) -> void:
	var clean := normalize_state(state)
	full_game_unlocked = bool(clean["full_game"])
	level_editor_unlocked = bool(clean["level_editor"])
	remove_ads = bool(clean["remove_ads"])

func _grant_product(product_id: String) -> void:
	if product_id == PRODUCT_FULL_GAME:
		full_game_unlocked = true
		remove_ads = true
	elif product_id == PRODUCT_LEVEL_EDITOR:
		level_editor_unlocked = true
	save_state()

func _send_native_purchase(product_id: String) -> bool:
	var store: Object = _native_store_singleton()
	if store == null:
		return false
	if store.has_method("purchase"):
		store.call("purchase", product_id)
		last_message = "Achat envoye au StoreKit"
		return true
	if store.has_method("purchase_product"):
		store.call("purchase_product", product_id)
		last_message = "Achat envoye au StoreKit"
		return true
	return false

func _send_native_restore() -> bool:
	var store: Object = _native_store_singleton()
	if store == null:
		return false
	for method in ["restore_purchases", "restore", "sync"]:
		if store.has_method(method):
			store.call(method)
			last_message = "Restore envoye au StoreKit"
			return true
	return false

func _native_store_singleton() -> Object:
	for name in ["RicocheyStoreKit", "StoreKit2", "GodotStoreKit2", "StoreKit"]:
		if Engine.has_singleton(name):
			return Engine.get_singleton(name)
	return null

func _native_ads_available() -> bool:
	for name in ["RicocheyAds", "AdMob", "GodotAdMob"]:
		if Engine.has_singleton(name):
			return true
	return false

func _call_native_ad(method: String) -> bool:
	for name in ["RicocheyAds", "AdMob", "GodotAdMob"]:
		if not Engine.has_singleton(name):
			continue
		var ads: Object = Engine.get_singleton(name)
		if ads != null and ads.has_method(method):
			ads.call(method)
			return true
	return false
