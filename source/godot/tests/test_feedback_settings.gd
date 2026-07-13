## Garde-fous des réglages de retour joueur : son, vibrations, migration de profil et géométrie UI.
extends SceneTree

const Progression := preload("res://core/progression.gd")
const Storage := preload("res://platform/storage.gd")
const AudioFx := preload("res://platform/audio.gd")
const Hud3D := preload("res://hud3d.gd")

const TEST_PATH := "user://test_feedback_profile.json"

var _ok := true

func _check(condition: bool, message: String) -> void:
	if not condition:
		_ok = false
		printerr("  ✗ %s" % message)

func _initialize() -> void:
	Storage.clear(TEST_PATH)
	_test_profile_defaults_and_migration()
	_test_profile_roundtrip()
	_test_audio_mute_is_immediate()
	_test_options_geometry()
	_test_data_options_geometry()
	_test_layout_toggle_discretion()
	_test_episode_menu_geometry()
	Storage.clear(TEST_PATH)
	print("✅ FEEDBACK SETTINGS OK" if _ok else "❌ FEEDBACK SETTINGS FAIL")
	quit(0 if _ok else 1)

func _test_profile_defaults_and_migration() -> void:
	var defaults := Progression.default_profile()
	_check(not bool(defaults["muted"]), "profil neuf : son actif")
	_check(bool(defaults["haptics"]), "profil neuf : vibrations actives")

	var legacy := Progression.normalize_profile({"muted": true})
	_check(bool(legacy["muted"]), "ancien profil : mute conservé")
	_check(bool(legacy["haptics"]), "ancien profil : vibrations ajoutées actives")

	var malformed := Progression.normalize_profile({"muted": "true", "haptics": "false"})
	_check(not bool(malformed["muted"]), "mute non booléen rejeté")
	_check(bool(malformed["haptics"]), "haptics non booléen revient au défaut sûr")

func _test_profile_roundtrip() -> void:
	var profile := Progression.normalize_profile({"muted": true, "haptics": false})
	_check(Storage.save_profile(profile, TEST_PATH), "sauvegarde feedback")
	var restored := Storage.load_profile(TEST_PATH)
	_check(bool(restored["muted"]), "mute persiste au roundtrip")
	_check(not bool(restored["haptics"]), "vibrations désactivées persistent au roundtrip")

func _test_audio_mute_is_immediate() -> void:
	var fx := AudioFx.new()
	get_root().add_child(fx)
	fx.play("gate", 0, 800.0, 100.0, 0.0)
	var cached_before := fx._sfx_cache.size()
	fx.set_muted(true)
	_check(fx.muted, "état audio muté")
	for player in fx._pool:
		_check(not player.playing, "mute arrête chaque voix active")
	fx.play("perfect", 0, 800.0, 100.0, 0.0)
	_check(fx._sfx_cache.size() == cached_before, "aucun son n'est synthétisé pendant le mute")
	fx.set_muted(false)
	_check(not fx.muted, "son réactivable")
	fx.free()

func _test_options_geometry() -> void:
	var hud := Hud3D.new()
	for size in [Vector2(1280.0, 720.0), Vector2(390.0, 844.0), Vector2(844.0, 390.0)]:
		hud.admin_available = false
		var panel := hud.options_panel_rect(size)
		for which in ["sound_toggle", "haptics_toggle"]:
			var button := hud.feedback_choice_rect(which, size)
			if not panel.encloses(button):
				printerr("    panel=%s button=%s" % [panel, button])
			_check(panel.encloses(button), "%s reste dans le panneau en %dx%d" % [which, int(size.x), int(size.y)])
			_check(button.size.x >= 44.0 and button.size.y >= 34.0, "%s garde une cible lisible/tactile" % which)
		var actions := [hud.restore_button_rect(size), hud.cosmetics_options_button_rect(size), hud.data_options_button_rect(size), hud.options_close_button_rect(size)]
		for action in actions:
			_check(panel.encloses(action), "action Options dans le panneau en %dx%d" % [int(size.x), int(size.y)])
			_check(action.size.x >= 44.0 and action.size.y >= 34.0, "action Options garde une cible tactile")
		_check(not actions[0].intersects(actions[1]) and not actions[1].intersects(actions[2]) and not actions[2].intersects(actions[3]), "RESTORE/STYLE/DONNEES/SORTIR distincts")
		_check(panel.position.x >= 0.0 and panel.position.y >= 0.0, "panneau visible en %dx%d" % [int(size.x), int(size.y)])
		_check(panel.end.x <= size.x and panel.end.y <= size.y, "panneau borné en %dx%d" % [int(size.x), int(size.y)])
		hud.admin_available = true
		var admin_panel := hud.options_panel_rect(size)
		var admin_actions := [hud.restore_button_rect(size), hud.cosmetics_options_button_rect(size), hud.data_options_button_rect(size), hud.admin_options_button_rect(size), hud.options_close_button_rect(size)]
		for action in admin_actions:
			_check(admin_panel.encloses(action), "action Admin dans Options en %dx%d" % [int(size.x), int(size.y)])
			_check(action.size.x >= 44.0 and action.size.y >= 34.0, "action Admin garde une cible tactile")
		for index in range(admin_actions.size() - 1):
			_check(not admin_actions[index].intersects(admin_actions[index + 1]), "RESTORE/STYLE/DONNEES/ADMIN/SORTIR distincts")
	hud.free()

func _test_data_options_geometry() -> void:
	var hud := Hud3D.new()
	for size in [Vector2(1280.0, 720.0), Vector2(390.0, 844.0), Vector2(844.0, 390.0)]:
		var panel := hud.data_options_panel_rect(size)
		var buttons := [hud.data_toggle_rect(size), hud.data_copy_rect(size), hud.data_clear_rect(size), hud.data_back_rect(size)]
		_check(panel.position.x >= 0.0 and panel.position.y >= 0.0 and panel.end.x <= size.x and panel.end.y <= size.y, "panneau Données borné en %dx%d" % [int(size.x), int(size.y)])
		for button in buttons:
			_check(panel.encloses(button), "bouton Données dans le panneau en %dx%d" % [int(size.x), int(size.y)])
			_check(button.size.x >= 44.0 and button.size.y >= 34.0, "bouton Données garde une cible tactile")
		_check(not buttons[1].intersects(buttons[2]), "COPIER et EFFACER distincts")
	hud.free()

func _test_layout_toggle_discretion() -> void:
	var hud := Hud3D.new()
	for size in [Vector2(1280.0, 720.0), Vector2(390.0, 844.0), Vector2(844.0, 390.0)]:
		var hit := hud.title_layout_button_rect(size)
		var visual := hud.layout_toggle_visual_rect(hit, true)
		_check(hit.encloses(visual), "pictogramme orientation dans sa hitbox")
		_check(visual.size.x <= 64.0 and visual.size.y <= 22.0, "pictogramme orientation discret")
		_check(hit.size.x >= 44.0 and hit.size.y >= 44.0, "hitbox orientation accessible")
	hud.free()

func _test_episode_menu_geometry() -> void:
	var hud := Hud3D.new()
	for size in [Vector2(1280.0, 720.0), Vector2(390.0, 844.0), Vector2(844.0, 390.0)]:
		var viewport := Rect2(Vector2.ZERO, size)
		var cards: Array[Rect2] = []
		for selection in ["episode1", "episode2", "episode3", "infinite"]:
			var card := hud.title_mode_button_rect(selection, size)
			cards.append(card)
			_check(viewport.encloses(card), "%s visible en %dx%d" % [selection, int(size.x), int(size.y)])
			_check(card.size.x >= 44.0 and card.size.y >= 42.0, "%s garde une cible lisible" % selection)
		for left in range(cards.size()):
			for right in range(left + 1, cards.size()):
				_check(not cards[left].intersects(cards[right]), "cartes épisodes distinctes")
	hud.free()
