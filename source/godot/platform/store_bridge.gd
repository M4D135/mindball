## Adaptateur minimal vers le plugin officiel Godot StoreKit 2.
##
## Le plugin officiel expose une classe iOS `GodotStoreKit2` via ClassDB, pas un
## singleton Engine. Ce bridge garde les appels dynamiques hors du modèle commerce
## afin que Web/desktop/headless compilent sans le binaire iOS.
class_name RicocheyStoreBridge
extends RefCounted

signal product_info_received(info: Variant)
signal transaction_state_changed(transaction: Variant)
signal synchronized(error: String)

var backend: Object = null
var backend_kind := ""

func setup(backend_override: Object = null) -> bool:
	backend = backend_override
	backend_kind = "test" if backend_override != null else ""
	if backend == null and ClassDB.class_exists("GodotStoreKit2"):
		backend = ClassDB.instantiate("GodotStoreKit2")
		backend_kind = "godot-storekit2"
	if backend == null:
		for singleton_name in ["GodotStoreKit2", "RicocheyStoreKit", "StoreKit2"]:
			if Engine.has_singleton(singleton_name):
				backend = Engine.get_singleton(singleton_name)
				backend_kind = "singleton"
				break
	if backend == null:
		return false
	_connect_signal("product_info_received", Callable(self, "_relay_product_info"))
	_connect_signal("transaction_state_changed", Callable(self, "_relay_transaction"))
	_connect_signal("synchronized", Callable(self, "_relay_synchronized"))
	return true

func is_available() -> bool:
	return backend != null

func request_product_info(product_id: String) -> bool:
	if backend == null or not backend.has_method("request_product_info"):
		return false
	backend.call("request_product_info", product_id)
	return true

func purchase_product(product_id: String) -> bool:
	if backend == null:
		return false
	if backend.has_method("purchase_product"):
		if _method_argument_count("purchase_product") >= 2:
			backend.call("purchase_product", product_id, 1)
		else:
			backend.call("purchase_product", product_id)
		return true
	if backend.has_method("purchase"):
		backend.call("purchase", {"product_id": product_id})
		return true
	return false

func restore_purchases() -> bool:
	if backend == null:
		return false
	for method_name in ["sync", "restore_purchases", "restore"]:
		if backend.has_method(method_name):
			backend.call(method_name)
			return true
	return false

func _connect_signal(signal_name: StringName, callback: Callable) -> void:
	if backend == null or not backend.has_signal(signal_name):
		return
	if not backend.is_connected(signal_name, callback):
		backend.connect(signal_name, callback)

func _method_argument_count(method_name: String) -> int:
	if backend == null:
		return -1
	for method: Dictionary in backend.get_method_list():
		if String(method.get("name", "")) == method_name:
			var args: Variant = method.get("args", [])
			return args.size() if args is Array else -1
	return -1

func _relay_product_info(info: Variant) -> void:
	product_info_received.emit(info)

func _relay_transaction(transaction: Variant) -> void:
	transaction_state_changed.emit(transaction)

func _relay_synchronized(error: String = "") -> void:
	synchronized.emit(error)
