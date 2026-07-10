## RicocheyCommerce — droits, produits et façade StoreKit asynchrone.
##
## Le fichier local est un cache offline. En natif, seuls les événements du
## bridge StoreKit accordent ou révoquent un produit. Le sandbox est explicite
## (`--store-sandbox`) et ne doit jamais s'activer dans un export boutique.
class_name RicocheyCommerce
extends RefCounted

const StoreBridge := preload("res://platform/store_bridge.gd")

signal changed

const PATH := "user://ricochey_entitlements.json"
const FREE_STAGE_COUNT := 5

const PRODUCT_FULL_GAME := "com.m4d135.ricochey.full_game"
const PRODUCT_LEVEL_EDITOR := "com.m4d135.ricochey.level_editor"
const PRODUCTS := [PRODUCT_FULL_GAME, PRODUCT_LEVEL_EDITOR]

const ENTITLEMENT_FULL_GAME := "full_game"
const ENTITLEMENT_LEVEL_EDITOR := "level_editor"

const STORE_UNAVAILABLE := "unavailable"
const STORE_SANDBOX := "sandbox"
const STORE_NATIVE := "native"

# Marqueur interne ajouté uniquement par main3d après validation du hostname Web.
# Un argument utilisateur identique reste sans effet dans un export desktop.
const WEB_LOCAL_SANDBOX_ARG := "--store-web-local-sandbox"

const OP_IDLE := "idle"
const OP_PURCHASING := "purchasing"
const OP_RESTORING := "restoring"

# Ordre de l'enum du plugin officiel Godot StoreKit 2 v0.2/main.
const TX_FAILED := 0
const TX_REFUNDED := 1
const TX_PENDING := 2
const TX_DEFERRED := 3
const TX_PURCHASED := 4
const TX_RESTORED := 5
const TX_EXPIRED := 6
const TX_CANCELED := 7

var full_game_unlocked := false
var level_editor_unlocked := false
var remove_ads := false
var last_message := ""
var last_error := ""
var sandbox_enabled := false
var store_mode := STORE_UNAVAILABLE
var operation := OP_IDLE
var pending_product_id := ""
var product_info: Dictionary = {}

var _path := PATH
var _bridge: RefCounted = null

static func default_state() -> Dictionary:
	return {
		"v": 2,
		"full_game": false,
		"level_editor": false,
		"remove_ads": false,
		"updated_ms": 0,
	}

static func normalize_state(raw: Variant) -> Dictionary:
	var state: Dictionary = raw if raw is Dictionary else {}
	var full := state.has("full_game") and state["full_game"] is bool and bool(state["full_game"])
	var editor := state.has("level_editor") and state["level_editor"] is bool and bool(state["level_editor"])
	var no_ads := state.has("remove_ads") and state["remove_ads"] is bool and bool(state["remove_ads"])
	return {
		"v": 2,
		"full_game": full,
		"level_editor": editor,
		"remove_ads": no_ads or full,
		"updated_ms": maxi(0, _safe_int(state.get("updated_ms", 0))),
	}

static func _safe_int(value: Variant) -> int:
	match typeof(value):
		TYPE_INT:
			return int(value)
		TYPE_FLOAT:
			return int(value)
		TYPE_STRING, TYPE_STRING_NAME:
			var text := String(value).strip_edges()
			return text.to_int() if text.is_valid_int() else 0
	return 0

func setup(args: Array = [], path: String = PATH, backend_override: Object = null) -> void:
	_path = path
	sandbox_enabled = sandbox_is_allowed(args, OS.is_debug_build(), OS.has_feature("web"))
	if sandbox_enabled and args.has("--store-reset"):
		clear_state()
	else:
		load_state()

	_bridge = StoreBridge.new()
	if _bridge.setup(backend_override):
		store_mode = STORE_NATIVE
		_bridge.product_info_received.connect(_on_product_info_received)
		_bridge.transaction_state_changed.connect(_on_transaction_state_changed)
		_bridge.synchronized.connect(_on_synchronized)
		_request_all_product_info()
	elif sandbox_enabled:
		store_mode = STORE_SANDBOX
		last_message = "SANDBOX LOCAL — AUCUN DEBIT"
	else:
		store_mode = STORE_UNAVAILABLE

static func sandbox_is_allowed(args: Array, debug_build: bool, web_runtime: bool) -> bool:
	return (debug_build and args.has("--store-sandbox")) \
		or (web_runtime and args.has(WEB_LOCAL_SANDBOX_ARG))

func set_storage_path(path: String) -> void:
	_path = path

func load_state(path: String = "") -> Dictionary:
	if path != "":
		_path = path
	var state := default_state()
	var main := _try_load_state(_path)
	if main != null:
		state = normalize_state(main)
	else:
		var backup := _try_load_state(_path + ".bak")
		if backup != null:
			state = normalize_state(backup)
	_apply_state(state)
	return state

func _try_load_state(path: String) -> Variant:
	if not FileAccess.file_exists(path):
		return null
	var file := FileAccess.open(path, FileAccess.READ)
	if file == null:
		return null
	var json := JSON.new()
	var parse_error := json.parse(file.get_as_text())
	file.close()
	if parse_error != OK:
		return null
	var parsed: Variant = json.data
	return parsed if parsed is Dictionary else null

func save_state(path: String = "") -> bool:
	if path != "":
		_path = path
	var text := JSON.stringify(_state_dict())
	var tmp_path := _path + ".tmp"
	var file := FileAccess.open(tmp_path, FileAccess.WRITE)
	if file == null:
		last_message = "Sauvegarde boutique impossible"
		return false
	file.store_string(text)
	file.close()
	var directory := DirAccess.open(_path.get_base_dir())
	if directory == null or directory.rename(tmp_path, _path) != OK:
		last_message = "Sauvegarde boutique refusee"
		return false
	var backup := FileAccess.open(_path + ".bak", FileAccess.WRITE)
	if backup != null:
		backup.store_string(text)
		backup.close()
	return true

func clear_state(path: String = "") -> void:
	if path != "":
		_path = path
	for suffix in ["", ".tmp", ".bak"]:
		var target: String = _path + String(suffix)
		if FileAccess.file_exists(target):
			DirAccess.remove_absolute(target)
	_apply_state(default_state())
	product_info.clear()
	operation = OP_IDLE
	pending_product_id = ""
	last_message = ""
	last_error = ""

func has_full_game() -> bool:
	return full_game_unlocked

func has_level_editor() -> bool:
	return level_editor_unlocked

func paid_ads_disabled() -> bool:
	return remove_ads or full_game_unlocked

func is_busy() -> bool:
	return operation != OP_IDLE

func is_store_available() -> bool:
	return store_mode == STORE_NATIVE or store_mode == STORE_SANDBOX

func is_known_product(product_id: String) -> bool:
	return product_id in PRODUCTS

func owns_product(product_id: String) -> bool:
	if product_id == PRODUCT_FULL_GAME:
		return has_full_game()
	if product_id == PRODUCT_LEVEL_EDITOR:
		return has_level_editor()
	return false

func product_for_entitlement(entitlement: String) -> String:
	match entitlement:
		ENTITLEMENT_FULL_GAME:
			return PRODUCT_FULL_GAME
		ENTITLEMENT_LEVEL_EDITOR:
			return PRODUCT_LEVEL_EDITOR
	return ""

func owns_entitlement(entitlement: String) -> bool:
	return owns_product(product_for_entitlement(entitlement))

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
		var source: Array = out["levels"]
		for index in range(mini(FREE_STAGE_COUNT, source.size())):
			levels.append(source[index])
	out["title"] = title
	out["levels"] = levels
	return out

func localized_price(product_id: String) -> String:
	var info: Variant = product_info.get(product_id, {})
	return String(info.get("localized_price", "")) if info is Dictionary else ""

func purchase_label(product_id: String) -> String:
	if operation == OP_PURCHASING and pending_product_id == product_id:
		return "VALIDATION..."
	if store_mode == STORE_SANDBOX:
		return "SIMULER ACHAT"
	if store_mode == STORE_UNAVAILABLE:
		return "APP iOS"
	var price := localized_price(product_id)
	return "ACHETER %s" % price if price != "" else "ACHETER"

func restore_label() -> String:
	return "RESTAURATION..." if operation == OP_RESTORING else "RESTAURER"

func availability_message() -> String:
	if store_mode == STORE_SANDBOX:
		return "SANDBOX LOCAL — AUCUN DEBIT"
	if store_mode == STORE_UNAVAILABLE:
		return "ACHATS DISPONIBLES DANS L'APP iOS"
	return ""

## Renvoie true uniquement si le droit a été accordé immédiatement (sandbox).
## En StoreKit natif, false signifie que la requête asynchrone est en attente.
func purchase_product(product_id: String) -> bool:
	last_error = ""
	if not is_known_product(product_id):
		last_message = "Produit boutique inconnu"
		last_error = last_message
		changed.emit()
		return false
	if is_busy():
		last_message = "Une operation boutique est deja en cours"
		changed.emit()
		return false
	if store_mode == STORE_SANDBOX:
		_grant_product(product_id)
		last_message = "Achat sandbox simule — aucun debit"
		changed.emit()
		return true
	if store_mode != STORE_NATIVE or _bridge == null:
		last_message = availability_message()
		changed.emit()
		return false
	operation = OP_PURCHASING
	pending_product_id = product_id
	last_message = "Validation Apple en cours..."
	if not _bridge.purchase_product(product_id):
		operation = OP_IDLE
		pending_product_id = ""
		last_message = "StoreKit ne peut pas lancer cet achat"
		last_error = last_message
	changed.emit()
	return false

func restore_purchases() -> bool:
	last_error = ""
	if is_busy():
		last_message = "Une operation boutique est deja en cours"
		changed.emit()
		return false
	if store_mode == STORE_SANDBOX:
		load_state()
		last_message = "Restauration sandbox terminee"
		changed.emit()
		return true
	if store_mode != STORE_NATIVE or _bridge == null:
		last_message = availability_message()
		changed.emit()
		return false
	operation = OP_RESTORING
	pending_product_id = ""
	last_message = "Restauration Apple en cours..."
	if not _bridge.restore_purchases():
		operation = OP_IDLE
		last_message = "StoreKit ne peut pas restaurer"
		last_error = last_message
		changed.emit()
		return false
	changed.emit()
	return true

## Compatibilité pour un bridge natif maison : ne fait confiance qu'aux IDs connus.
func grant_from_native(product_id: String) -> bool:
	if not is_known_product(product_id):
		last_message = "Produit natif refuse"
		last_error = last_message
		changed.emit()
		return false
	_grant_product(product_id)
	operation = OP_IDLE
	pending_product_id = ""
	last_message = "Achat restaure"
	changed.emit()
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
		"v": 2,
		"full_game": full_game_unlocked,
		"level_editor": level_editor_unlocked,
		"remove_ads": paid_ads_disabled(),
		"updated_ms": int(Time.get_unix_time_from_system() * 1000.0),
	}

func _apply_state(state: Dictionary) -> void:
	var clean := normalize_state(state)
	full_game_unlocked = bool(clean["full_game"])
	level_editor_unlocked = bool(clean["level_editor"])
	remove_ads = bool(clean["remove_ads"])

func _grant_product(product_id: String) -> bool:
	if not is_known_product(product_id):
		return false
	if product_id == PRODUCT_FULL_GAME:
		full_game_unlocked = true
		remove_ads = true
	elif product_id == PRODUCT_LEVEL_EDITOR:
		level_editor_unlocked = true
	save_state()
	return true

func _revoke_product(product_id: String) -> bool:
	if not is_known_product(product_id):
		return false
	if product_id == PRODUCT_FULL_GAME:
		full_game_unlocked = false
		remove_ads = false
	elif product_id == PRODUCT_LEVEL_EDITOR:
		level_editor_unlocked = false
	save_state()
	return true

func _request_all_product_info() -> void:
	if _bridge == null:
		return
	for product_id in PRODUCTS:
		_bridge.request_product_info(product_id)

func _on_product_info_received(payload: Variant) -> void:
	var error := String(_payload_value(payload, "error", ""))
	if error != "":
		last_error = error
		if operation == OP_RESTORING:
			operation = OP_IDLE
			last_message = "Restauration incomplete"
		changed.emit()
		return
	var product_id := String(_payload_value(payload, "product_id", ""))
	if not is_known_product(product_id):
		last_error = "Produit retourne inconnu"
		changed.emit()
		return
	var info := {
		"product_id": product_id,
		"display_name": String(_payload_value(payload, "display_name", "")),
		"description": String(_payload_value(payload, "description", "")),
		"is_purchased": bool(_payload_value(payload, "is_purchased", false)),
		"currency_code": String(_payload_value(payload, "currency_code", "")),
		"localized_price": String(_payload_value(payload, "localized_price", "")),
	}
	product_info[product_id] = info
	if bool(info["is_purchased"]):
		_grant_product(product_id)
	else:
		_revoke_product(product_id)
	changed.emit()

func _on_transaction_state_changed(payload: Variant) -> void:
	var error := String(_payload_value(payload, "error", ""))
	if error != "":
		operation = OP_IDLE
		pending_product_id = ""
		last_error = error
		last_message = "Achat refuse : %s" % error
		changed.emit()
		return
	var product_id := String(_payload_value(payload, "product_id", pending_product_id))
	var state := int(_payload_value(payload, "transaction_state", TX_FAILED))
	if not is_known_product(product_id):
		operation = OP_IDLE
		pending_product_id = ""
		last_error = "Transaction produit inconnu"
		last_message = last_error
		changed.emit()
		return
	match state:
		TX_PURCHASED:
			_grant_product(product_id)
			operation = OP_IDLE
			pending_product_id = ""
			last_message = "Achat valide"
		TX_RESTORED:
			_grant_product(product_id)
			operation = OP_IDLE
			pending_product_id = ""
			last_message = "Achat restaure"
		TX_REFUNDED, TX_EXPIRED:
			_revoke_product(product_id)
			operation = OP_IDLE
			pending_product_id = ""
			last_message = "Achat rembourse — acces retire"
		TX_PENDING, TX_DEFERRED:
			operation = OP_PURCHASING
			pending_product_id = product_id
			last_message = "Achat en attente d'approbation"
		TX_CANCELED:
			operation = OP_IDLE
			pending_product_id = ""
			last_message = "Achat annule"
		_:
			operation = OP_IDLE
			pending_product_id = ""
			last_message = "Achat echoue"
	changed.emit()

func _on_synchronized(error: String = "") -> void:
	operation = OP_IDLE
	pending_product_id = ""
	last_error = error
	last_message = "Achats synchronises" if error == "" else "Restauration refusee : %s" % error
	_request_all_product_info()
	changed.emit()

func _payload_value(payload: Variant, key: String, fallback: Variant) -> Variant:
	if payload is Dictionary:
		return payload.get(key, fallback)
	if payload is Object:
		var value: Variant = payload.get(key)
		return fallback if value == null else value
	return fallback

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
