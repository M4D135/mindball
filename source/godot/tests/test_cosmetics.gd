## Contrat des cosmétiques : mapping visuel pur, géométrie tactile et achat/équipement persistant.
extends SceneTree

const Cosmetics := preload("res://core/cosmetics.gd")
const Progression := preload("res://core/progression.gd")
const Storage := preload("res://platform/storage.gd")
const Hud3D := preload("res://hud3d.gd")
const Main3D := preload("res://main3d.gd")

const TEST_PATH := "user://test_cosmetics_profile.json"

var _ok := true


func _check(condition: bool, message: String) -> void:
	if not condition:
		_ok = false
		printerr("  ✗ " + message)


func _initialize() -> void:
	Storage.clear(TEST_PATH)
	_test_catalog_and_appearance()
	_test_touch_geometry()
	_test_purchase_and_persistence()
	Storage.clear(TEST_PATH)
	print("✅ COSMETIQUES: éclats locaux + aperçu tactile + rendu cohérent" if _ok else "❌ COSMETIQUES")
	quit(0 if _ok else 1)


func _test_catalog_and_appearance() -> void:
	_check(Cosmetics.catalog(Cosmetics.KIND_BALL).size() == 5, "cinq styles de bille")
	_check(Cosmetics.catalog(Cosmetics.KIND_PADDLE).size() == 5, "cinq styles de raquette")
	_check(Cosmetics.catalog("invalide").is_empty(), "type inconnu refusé")
	_check(Cosmetics.skin(Cosmetics.KIND_BALL, 99).is_empty(), "index inconnu refusé")

	var defaults := Progression.default_profile()
	var first_goal := Cosmetics.next_goal(defaults)
	_check(String(first_goal.get("kind", "")) == Cosmetics.KIND_PADDLE and int(first_goal.get("index", 0)) == 1, "Cyan est le premier objectif")
	_check(int(first_goal.get("price", 0)) == 150 and int(first_goal.get("remaining", 0)) == 150, "objectif expose prix et reste")
	var ready_goal := Cosmetics.next_goal(Progression.normalize_profile({"shards": 160}))
	_check(bool(ready_goal.get("affordable", false)) and is_equal_approx(float(ready_goal.get("progress", 0.0)), 1.0), "objectif prêt borné à 100 %")
	var second_goal := Cosmetics.next_goal(Progression.normalize_profile({"shards": 160, "ownedPaddle": [0, 1]}))
	_check(String(second_goal.get("kind", "")) == Cosmetics.KIND_BALL and int(second_goal.get("price", 0)) == 200, "Or suit Cyan par prix")
	var complete_goal := Cosmetics.next_goal(Progression.normalize_profile({"ownedBall": [0, 1, 2, 3, 4], "ownedPaddle": [0, 1, 2, 3, 4]}))
	_check(complete_goal.is_empty(), "collection complète sans faux objectif")
	var default_ball := Cosmetics.ball_appearance(defaults)
	_check((default_ball.get("albedo", Color.BLACK) as Color).is_equal_approx(Color(0.96, 0.97, 1.0)), "acier conserve le chrome blanc")
	_check(is_equal_approx(float(default_ball.get("metallic", 0.0)), 1.0), "bille toujours métallique")
	var gold := Progression.normalize_profile({"ownedBall": [0, 1], "ballSkin": 1})
	var gold_ball := Cosmetics.ball_appearance(gold)
	_check(not (gold_ball.get("albedo", Color.BLACK) as Color).is_equal_approx(default_ball.get("albedo", Color.BLACK)), "or teinte réellement la bille")
	_check(float(Cosmetics.ball_appearance(gold, true).get("roughness", 0.0)) >= 0.14, "disco conserve ses facettes mates")
	_check(Cosmetics.material(gold, Cosmetics.KIND_BALL) == "gold", "matière bille équipée")

	var theme := Color(0.1, 0.8, 1.0)
	_check(Cosmetics.paddle_color(defaults, theme).is_equal_approx(theme), "raquette par défaut suit le thème")
	var amber := Progression.normalize_profile({"ownedPaddle": [0, 2], "paddleSkin": 2})
	_check(not Cosmetics.paddle_color(amber, theme).is_equal_approx(theme), "skin raquette visible")
	_check(Cosmetics.material(amber, Cosmetics.KIND_PADDLE) == "gold", "timbre raquette suit le skin")
	var stage_trail := Color(0.2, 0.4, 1.0)
	_check(Cosmetics.trail_color(defaults, stage_trail).is_equal_approx(stage_trail), "traînée par défaut inchangée")
	_check(not Cosmetics.trail_color(gold, stage_trail).is_equal_approx(stage_trail), "traînée de skin visible")


func _test_touch_geometry() -> void:
	var hud := Hud3D.new()
	hud.profile_shards = 50
	_check(hud.cosmetics_goal_text().contains("PROCHAIN CYAN") and hud.cosmetics_goal_text().contains("50/150"), "HUD annonce le prochain objectif")
	hud.profile_shards = 160
	_check(hud.cosmetics_goal_text().contains("CYAN DISPONIBLE"), "HUD annonce un style abordable")
	hud.cosmetic_owned_ball = [0, 1, 2, 3, 4]
	hud.cosmetic_owned_paddle = [0, 1, 2, 3, 4]
	_check(hud.cosmetics_goal_text().contains("COLLECTION COMPLETE"), "HUD reconnaît la collection complète")
	for size in [Vector2(1280.0, 720.0), Vector2(390.0, 844.0), Vector2(844.0, 390.0)]:
		var viewport := Rect2(Vector2.ZERO, size)
		var panel := hud.cosmetics_panel_rect(size)
		_check(viewport.encloses(panel), "panneau Style borné en %dx%d" % [int(size.x), int(size.y)])
		_check(panel.encloses(hud.cosmetics_back_rect(size)), "retour Style dans le panneau")
		_check(hud.cosmetics_back_rect(size).size.y >= 34.0, "retour Style tactile")
		var previous_row := Rect2()
		for kind in Cosmetics.KINDS:
			var row := hud.cosmetics_row_rect(kind, size)
			_check(panel.encloses(row), "rangée %s dans le panneau" % kind)
			if previous_row.size.x > 0.0:
				_check(not previous_row.intersects(row), "rangées bille/raquette distinctes")
			previous_row = row
			var previous_card := Rect2()
			for index in range(Cosmetics.catalog(kind).size()):
				var card := hud.cosmetic_card_rect(kind, index, size)
				_check(panel.encloses(card), "carte %s %d bornée" % [kind, index])
				_check(card.size.x >= 44.0 and card.size.y >= 44.0, "carte %s %d tactile" % [kind, index])
				if previous_card.size.x > 0.0:
					_check(not previous_card.intersects(card), "cartes %s distinctes" % kind)
				previous_card = card
	var hud_source := FileAccess.get_file_as_string("res://hud3d.gd")
	_check(hud_source.contains("if not options_open:") and hud_source.contains("if options_open and String(game.status)"), "commandes du titre masquées derrière Options")
	hud.free()


func _test_purchase_and_persistence() -> void:
	var main := Main3D.new()
	main.profile = Progression.normalize_profile({"shards": 500})
	_check(main.select_cosmetic(Cosmetics.KIND_BALL, 1, TEST_PATH), "achat Or accepté")
	_check(int(main.profile["shards"]) == 300 and int(main.profile["ballSkin"]) == 1, "achat Or débité et équipé")
	var restored := Storage.load_profile(TEST_PATH)
	_check(int(restored["shards"]) == 300 and int(restored["ballSkin"]) == 1, "style bille persiste")
	_check(main.select_cosmetic(Cosmetics.KIND_BALL, 1, TEST_PATH), "rééquipement accepté")
	_check(int(main.profile["shards"]) == 300, "rééquipement gratuit")
	_check(not main.select_cosmetic(Cosmetics.KIND_BALL, 4, TEST_PATH), "Plasma trop cher refusé")
	_check(int(main.profile["shards"]) == 300 and not (main.profile["ownedBall"] as Array).has(4), "refus sans débit")
	_check(main.select_cosmetic(Cosmetics.KIND_PADDLE, 1, TEST_PATH), "achat Cyan accepté")
	_check(int(main.profile["shards"]) == 150 and int(main.profile["paddleSkin"]) == 1, "raquette indépendante et persistée")
	_check(not main.select_cosmetic("invalide", 0, TEST_PATH), "type hostile refusé")
	_check(int(main.profile["shards"]) == 150, "type hostile sans débit")
	main.profile["shards"] = 500
	var before_write_failure := main.profile.duplicate(true)
	_check(not main.select_cosmetic(Cosmetics.KIND_BALL, 2, TEST_PATH + "/impossible.json"), "échec disque signalé")
	_check(main.profile == before_write_failure, "échec disque annule achat, débit et équipement")
	main.free()
