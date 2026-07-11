## Contrat de fin de demo : victoire/recompense avant offre, achat explicite et
## panneau de conversion borne dans les formats Web cibles.
extends SceneTree

const Flow := preload("res://platform/demo_completion_flow.gd")
const Hud3D := preload("res://hud3d.gd")
const Main3D := preload("res://main3d.gd")
const Game := preload("res://core/game.gd")
const InputState := preload("res://core/input_state.gd")
const EpisodeCatalog := preload("res://core/episode_catalog.gd")
const Progression := preload("res://core/progression.gd")
const Commerce := preload("res://platform/commerce.gd")

const TEST_STORE_PATH := "user://test_demo_completion_entitlements.json"

var _ok := true


func _check(condition: bool, message: String) -> void:
	if not condition:
		_ok = false
		printerr("  FAIL " + message)


func _initialize() -> void:
	_test_flow()
	_test_copy_and_geometry()
	_test_main_integration()
	print("✅ DEMO COMPLETION: recompense visible + offre explicite + retour menu" if _ok else "❌ DEMO COMPLETION")
	quit(0 if _ok else 1)


func _test_flow() -> void:
	_check(Flow.should_arm(true, "win", true), "victoire de demo joueur armee")
	_check(not Flow.should_arm(false, "win", true), "attract/admin/editeur exclus")
	_check(not Flow.should_arm(true, "gameover", true), "game over sans offre automatique")
	_check(not Flow.should_arm(true, "win", false), "jeu complet sans conversion demo")
	var flow := Flow.new()
	_check(not flow.is_celebrating() and not flow.is_offer(), "etat initial neutre")
	flow.arm()
	_check(flow.is_celebrating() and not flow.is_offer(), "celebration visible avant offre")
	_check(flow.open_offer(), "action explicite ouvre offre")
	_check(not flow.is_celebrating() and flow.is_offer(), "offre distincte de la celebration")
	_check(not flow.open_offer(), "aucun double declenchement")
	flow.clear()
	_check(not flow.is_celebrating() and not flow.is_offer(), "fin de parcours nettoyee")


func _test_copy_and_geometry() -> void:
	var hud := Hud3D.new()
	hud.demo_completion_celebrating = true
	_check(hud.terminal_prompt("ULTIMATE LIGHT") == "TOUCHE POUR LA SUITE", "victoire ne promet pas un replay")
	_check(hud.terminal_prompt("PAUSE") == "TAP POUR REPRENDRE", "pause inchangee")
	hud.demo_completion_celebrating = false
	_check(hud.terminal_prompt("ULTIMATE LIGHT") == "TAP POUR REJOUER", "autres victoires rejouables")
	for size in [Vector2(1280.0, 720.0), Vector2(390.0, 844.0), Vector2(844.0, 390.0), Vector2(800.0, 600.0)]:
		var viewport := Rect2(Vector2.ZERO, size)
		var panel := hud.paywall_panel_rect(size)
		var buy := hud.paywall_buy_rect(size)
		var restore := hud.paywall_restore_rect(size)
		var close := hud.paywall_close_rect(size)
		_check(viewport.encloses(panel), "panneau borne en %dx%d" % [int(size.x), int(size.y)])
		for button in [buy, restore, close]:
			_check(panel.encloses(button), "action dans le panneau en %dx%d" % [int(size.x), int(size.y)])
			_check(button.size.y >= 42.0, "cible tactile >= 42 en %dx%d" % [int(size.x), int(size.y)])
		_check(not buy.intersects(restore) and not buy.intersects(close), "achat separe des sorties en %dx%d" % [int(size.x), int(size.y)])
		_check(not restore.intersects(close), "restaurer et fermer distincts en %dx%d" % [int(size.x), int(size.y)])
	hud.free()


func _test_main_integration() -> void:
	var main := Main3D.new()
	main.game = Game.new()
	main.inp = InputState.new()
	main.profile = Progression.default_profile()
	main.commerce = Commerce.new()
	main.commerce.clear_state(TEST_STORE_PATH)
	main.commerce.setup(["--store-sandbox"], TEST_STORE_PATH)
	main._generatedPack = EpisodeCatalog.pack("episode1")
	main._campaignMode = "generated"
	main.game.status = "win"
	main._demoCompletion.arm()
	main._open_demo_completion_offer()
	_check(main._paywallOpen and main._demoCompletion.is_offer(), "premier geste ouvre le panneau")
	_check(not main.commerce.has_full_game(), "ouverture seule sans achat")
	main._close_paywall()
	_check(main.game.status == "title" and not main._paywallOpen, "fermer la conversion revient au titre")
	_check(not main._demoCompletion.is_offer(), "etat conversion nettoye au retour")
	main.game.status = "win"
	main._demoCompletion.arm()
	main._open_demo_completion_offer()
	main._buy_paywall_product()
	_check(main.commerce.has_full_game(), "second geste sandbox accorde le droit")
	_check(main.game.status == "title" and not main._paywallOpen, "achat termine aussi au titre")
	main.commerce.clear_state(TEST_STORE_PATH)
	main.free()

	var file := FileAccess.open("res://main3d.gd", FileAccess.READ)
	_check(file != null, "main3d lisible")
	if file == null:
		return
	var source := file.get_as_text()
	file.close()
	_check(source.contains("DemoCompletionFlow.should_arm(player_run"), "fin de demo reservee au vrai run joueur")
	_check(source.contains("_demoCompletion.arm()"), "victoire arme la celebration")
	_check(source.contains("_open_demo_completion_offer()"), "premiere action ouvre seulement offre")
	_check(source.contains("_finish_demo_completion_to_title()"), "fermeture retourne au menu")
	_check(not source.contains("_open_paywall(RicocheyCommerce.ENTITLEMENT_FULL_GAME, \"DEMO TERMINEE\")"), "paywall immediat retire")
