extends SceneTree

const Commerce := preload("res://platform/commerce.gd")

const TEST_PATH := "user://test_ricochey_entitlements.json"

class MockStore:
	extends RefCounted

	signal product_info_received(info: Variant)
	signal transaction_state_changed(transaction: Variant)
	signal synchronized(error: String)

	var info_requests: Array[String] = []
	var purchase_calls: Array[String] = []
	var sync_calls := 0

	func request_product_info(product_id: String):
		info_requests.append(product_id)
		return product_info_received

	func purchase_product(product_id: String, _quantity: int = 1):
		purchase_calls.append(product_id)
		return transaction_state_changed

	func sync():
		sync_calls += 1
		return synchronized

var _ok := true

func _check(condition: bool, message: String) -> void:
	if not condition:
		_ok = false
		printerr("  FAIL " + message)

func _initialize() -> void:
	_test_demo_and_sandbox()
	_test_release_lock_and_recovery()
	_test_native_async_contract()
	_test_no_release_bypass()
	Commerce.new().clear_state(TEST_PATH)
	if _ok:
		print("✅ COMMERCE: demo + sandbox explicite + StoreKit async + remboursements")
	else:
		printerr("❌ COMMERCE")
	quit(0 if _ok else 1)

func _test_demo_and_sandbox() -> void:
	_check(Commerce.sandbox_is_allowed(["--store-sandbox"], true, false), "sandbox CLI autorise en debug")
	_check(not Commerce.sandbox_is_allowed(["--store-sandbox"], false, false), "sandbox CLI refuse en release desktop")
	_check(Commerce.sandbox_is_allowed([Commerce.WEB_LOCAL_SANDBOX_ARG], false, true), "marqueur localhost autorise en Web release")
	_check(not Commerce.sandbox_is_allowed([Commerce.WEB_LOCAL_SANDBOX_ARG], false, false), "marqueur Web refuse en desktop")
	var commerce := Commerce.new()
	commerce.clear_state(TEST_PATH)
	commerce.setup(["--store-sandbox"], TEST_PATH)
	_check(commerce.store_mode == Commerce.STORE_SANDBOX, "sandbox explicite actif")
	_check(not commerce.has_full_game(), "defaut jeu complet verrouille")
	_check(not commerce.has_level_editor(), "defaut editeur verrouille")
	_check(commerce.uses_demo_pack("generated"), "campagne IA utilise la demo")
	var pack := {"title": "Pack", "levels": [1, 2, 3, 4, 5, 6, 7]}
	var demo := commerce.demo_pack(pack, "Demo")
	_check(demo["levels"].size() == Commerce.FREE_STAGE_COUNT, "demo bornee a cinq stages")
	_check(pack["levels"].size() == 7, "pack source intact")
	_check(not commerce.mode_is_startable("infinite"), "infini verrouille")
	_check(not commerce.purchase_product("produit.inconnu"), "produit inconnu refuse")
	_check(not commerce.has_full_game(), "produit inconnu n'accorde rien")
	_check(commerce.purchase_product(Commerce.PRODUCT_FULL_GAME), "achat sandbox immediat")
	_check(commerce.has_full_game(), "jeu complet accorde en sandbox")
	_check(commerce.paid_ads_disabled(), "achat complet coupe les pubs")
	_check(commerce.purchase_label(Commerce.PRODUCT_LEVEL_EDITOR) == "SIMULER ACHAT", "libelle sandbox explicite")
	_check(FileAccess.file_exists(TEST_PATH + ".bak"), "cache boutique garde un backup")

func _test_release_lock_and_recovery() -> void:
	# Le droit sandbox precedent doit survivre comme cache offline, mais aucun nouvel
	# achat ne peut etre accorde sans bridge natif ni flag explicite.
	var release := Commerce.new()
	release.setup([], TEST_PATH)
	_check(release.store_mode == Commerce.STORE_UNAVAILABLE, "release sans plugin verrouille le store")
	_check(release.has_full_game(), "droit cache survit au redemarrage")
	_check(not release.purchase_product(Commerce.PRODUCT_LEVEL_EDITOR), "release sans StoreKit ne debloque pas")
	_check(not release.has_level_editor(), "editeur reste verrouille")
	_check(not release.grant_from_native("produit.inconnu"), "callback natif inconnu refuse")

	# Corruption du principal : le dernier cache valide est recupere depuis .bak.
	var file := FileAccess.open(TEST_PATH, FileAccess.WRITE)
	_check(file != null, "fichier boutique corruptible pour test")
	if file != null:
		file.store_string("{ corruption ,,,")
		file.close()
	var recovered := Commerce.new()
	recovered.setup([], TEST_PATH)
	_check(recovered.has_full_game(), "cache boutique recupere depuis backup")
	recovered.clear_state(TEST_PATH)

func _test_native_async_contract() -> void:
	var mock := MockStore.new()
	var native := Commerce.new()
	native.clear_state(TEST_PATH)
	var changed_count := [0]
	native.changed.connect(func() -> void: changed_count[0] += 1)
	native.setup([], TEST_PATH, mock)
	_check(native.store_mode == Commerce.STORE_NATIVE, "bridge injecte detecte comme natif")
	_check(mock.info_requests == Commerce.PRODUCTS, "prix des deux produits demandes au demarrage")

	mock.product_info_received.emit({
		"error": "",
		"product_id": Commerce.PRODUCT_FULL_GAME,
		"display_name": "Jeu complet",
		"description": "Tout Ricochey",
		"is_purchased": false,
		"currency_code": "EUR",
		"localized_price": "4,99 €",
	})
	_check(native.localized_price(Commerce.PRODUCT_FULL_GAME) == "4,99 €", "prix localise memorise")
	_check(native.purchase_label(Commerce.PRODUCT_FULL_GAME).contains("4,99 €"), "prix localise affiche dans achat")

	_check(not native.purchase_product(Commerce.PRODUCT_FULL_GAME), "achat natif reste asynchrone")
	_check(mock.purchase_calls == [Commerce.PRODUCT_FULL_GAME], "appel purchase_product exact")
	_check(native.is_busy(), "achat marque en cours")
	_check(not native.has_full_game(), "requete seule n'accorde aucun droit")
	mock.transaction_state_changed.emit({
		"error": "",
		"product_id": Commerce.PRODUCT_FULL_GAME,
		"transaction_state": Commerce.TX_PENDING,
	})
	_check(native.is_busy(), "achat pending reste en attente")
	_check(not native.has_full_game(), "pending ne debloque pas")
	mock.transaction_state_changed.emit({
		"error": "",
		"product_id": Commerce.PRODUCT_FULL_GAME,
		"transaction_state": Commerce.TX_PURCHASED,
	})
	_check(native.has_full_game(), "transaction purchased debloque")
	_check(not native.is_busy(), "achat termine revient idle")

	mock.transaction_state_changed.emit({
		"error": "",
		"product_id": Commerce.PRODUCT_FULL_GAME,
		"transaction_state": Commerce.TX_REFUNDED,
	})
	_check(not native.has_full_game(), "remboursement revoque le jeu complet")
	_check(not native.paid_ads_disabled(), "remboursement reactive la politique gratuite")

	native.purchase_product(Commerce.PRODUCT_LEVEL_EDITOR)
	mock.transaction_state_changed.emit({
		"error": "",
		"product_id": Commerce.PRODUCT_LEVEL_EDITOR,
		"transaction_state": Commerce.TX_CANCELED,
	})
	_check(not native.has_level_editor(), "annulation ne debloque pas l'editeur")
	mock.transaction_state_changed.emit({
		"error": "",
		"product_id": Commerce.PRODUCT_LEVEL_EDITOR,
		"transaction_state": Commerce.TX_RESTORED,
	})
	_check(native.has_level_editor(), "transaction restored debloque l'editeur")

	_check(native.restore_purchases(), "sync StoreKit lancee par action utilisateur")
	_check(native.operation == Commerce.OP_RESTORING, "restore marque en cours")
	_check(mock.sync_calls == 1, "sync appelee exactement une fois")
	mock.synchronized.emit("Reseau indisponible")
	_check(native.operation == Commerce.OP_IDLE, "erreur synchronized termine le restore")
	_check(native.last_error == "Reseau indisponible", "erreur de restauration exposee a l'UI")
	_check(native.restore_purchases(), "restauration relancable apres erreur")
	_check(mock.sync_calls == 2, "seconde sync appelee exactement une fois")
	mock.synchronized.emit("")
	_check(native.operation == Commerce.OP_IDLE, "signal synchronized termine le restore")
	_check(mock.info_requests.size() == 6, "chaque restore revalide les deux produits")
	_check(changed_count[0] >= 6, "UI notifiee des transitions asynchrones")

func _test_no_release_bypass() -> void:
	var file := FileAccess.open("res://main3d.gd", FileAccess.READ)
	_check(file != null, "main3d.gd lisible")
	if file == null:
		return
	var source := file.get_as_text()
	file.close()
	_check(not source.contains("PRE_RELEASE_UNLOCK_ALL"), "aucun unlock-all compile dans le runtime")
	_check(not source.contains("_unlock_web_demo_editor"), "aucun achat Web automatique cache")
	_check(source.contains("WEB_LOCAL_SANDBOX_ARG"), "sandbox Web passe par un marqueur localhost interne")
