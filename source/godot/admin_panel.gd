## Panneau admin local : authentification, saut de stage, vies infinies et éditeur.
## Il n'est instancié que lorsque RicocheyAdminAccess autorise le runtime.
class_name RicocheyAdminPanel
extends Control

signal code_submitted(code: String)
signal test_stage_requested(stage: int)
signal edit_requested
signal infinite_lives_changed(enabled: bool)
signal title_requested
signal deactivate_requested

var _card: PanelContainer
var _login: VBoxContainer
var _tools: VBoxContainer
var _code: LineEdit
var _status: Label
var _stage: SpinBox
var _infinite: CheckButton
var _unlocked := false


func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_STOP
	_build_ui()
	get_viewport().size_changed.connect(_fit_card)
	_fit_card()
	hide()


func _panel_style() -> StyleBoxFlat:
	var style := StyleBoxFlat.new()
	style.bg_color = Color(0.008, 0.014, 0.035, 0.98)
	style.border_color = Color(0.12, 0.92, 1.0, 0.92)
	style.set_border_width_all(2)
	style.set_corner_radius_all(8)
	style.content_margin_left = 24.0
	style.content_margin_right = 24.0
	style.content_margin_top = 22.0
	style.content_margin_bottom = 22.0
	return style


func _button(text: String, callback: Callable) -> Button:
	var button := Button.new()
	button.text = text
	button.custom_minimum_size = Vector2(0.0, 48.0)
	button.pressed.connect(callback)
	return button


func _heading(text: String, size: int) -> Label:
	var label := Label.new()
	label.text = text
	label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	label.add_theme_font_size_override("font_size", size)
	label.add_theme_color_override("font_color", Color(0.82, 0.98, 1.0))
	return label


func _build_ui() -> void:
	var shade := ColorRect.new()
	shade.color = Color(0.0, 0.0, 0.01, 0.82)
	shade.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	add_child(shade)
	var center := CenterContainer.new()
	center.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	add_child(center)
	_card = PanelContainer.new()
	_card.add_theme_stylebox_override("panel", _panel_style())
	center.add_child(_card)
	var scroll := ScrollContainer.new()
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	scroll.vertical_scroll_mode = ScrollContainer.SCROLL_MODE_AUTO
	scroll.follow_focus = true
	scroll.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	_card.add_child(scroll)
	var root := VBoxContainer.new()
	root.add_theme_constant_override("separation", 14)
	root.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.add_child(root)
	root.add_child(_heading("ADMIN LOCAL", 30))
	var warning := _heading("OUTILS DE TEST · AUCUNE PROGRESSION SAUVEE", 13)
	warning.add_theme_color_override("font_color", Color(1.0, 0.72, 0.24))
	root.add_child(warning)
	var access := _heading("DROITS COMPLETS · 50 STAGES · TOUS STYLES · EDITEUR", 12)
	access.add_theme_color_override("font_color", Color(0.42, 1.0, 0.72))
	root.add_child(access)
	_status = _heading("Entrez le code de développement", 15)
	root.add_child(_status)
	_login = VBoxContainer.new()
	_login.add_theme_constant_override("separation", 12)
	root.add_child(_login)
	_code = LineEdit.new()
	_code.placeholder_text = "CODE ADMIN"
	_code.secret = true
	_code.custom_minimum_size = Vector2(0.0, 48.0)
	_code.text_submitted.connect(func(_value: String): _submit_code())
	_login.add_child(_code)
	_login.add_child(_button("DEVERROUILLER", _submit_code))
	_login.add_child(_button("FERMER", close))
	_tools = VBoxContainer.new()
	_tools.add_theme_constant_override("separation", 12)
	_tools.hide()
	root.add_child(_tools)
	var stage_row := HBoxContainer.new()
	stage_row.add_theme_constant_override("separation", 10)
	var stage_label := Label.new()
	stage_label.text = "STAGE"
	stage_label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	stage_label.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	stage_row.add_child(stage_label)
	_stage = SpinBox.new()
	_stage.min_value = 1.0
	_stage.max_value = 50.0
	_stage.step = 1.0
	_stage.value = 1.0
	_stage.custom_minimum_size = Vector2(150.0, 48.0)
	stage_row.add_child(_stage)
	_tools.add_child(stage_row)
	_tools.add_child(_button("TESTER CE STAGE", func(): test_stage_requested.emit(int(_stage.value))))
	_infinite = CheckButton.new()
	_infinite.text = "GOD MODE · VIES INFINIES"
	_infinite.button_pressed = true
	_infinite.custom_minimum_size = Vector2(0.0, 48.0)
	_infinite.toggled.connect(func(enabled: bool): infinite_lives_changed.emit(enabled))
	_tools.add_child(_infinite)
	_tools.add_child(_button("EDITER LE BROUILLON EPISODE 1", func(): edit_requested.emit()))
	_tools.add_child(_button("RETOUR AU MENU COMPLET", func(): title_requested.emit()))
	_tools.add_child(_button("FERMER LE PANNEAU (F8)", close))
	_tools.add_child(_button("QUITTER LE MODE ADMIN", func(): deactivate_requested.emit()))


func _fit_card() -> void:
	if _card == null:
		return
	var viewport_size := get_viewport_rect().size
	var desired_height := 660.0 if _unlocked else 370.0
	_card.custom_minimum_size = Vector2(
		clampf(viewport_size.x - 32.0, 280.0, 560.0),
		minf(desired_height, maxf(260.0, viewport_size.y - 24.0))
	)


func _submit_code() -> void:
	code_submitted.emit(_code.text)


func open() -> void:
	show()
	if not _unlocked:
		_code.call_deferred("grab_focus")


func close() -> void:
	hide()


func toggle() -> void:
	if visible:
		close()
	else:
		open()


func unlock() -> void:
	_unlocked = true
	_code.text = ""
	_login.hide()
	_tools.show()
	_status.text = "MODE ADMIN ACTIF"
	_status.add_theme_color_override("font_color", Color(0.30, 1.0, 0.55))
	_fit_card()


func lock_and_close() -> void:
	_unlocked = false
	_login.show()
	_tools.hide()
	_status.text = "Entrez le code de développement"
	_status.add_theme_color_override("font_color", Color(0.82, 0.98, 1.0))
	_code.text = ""
	_fit_card()
	close()


func reject_code() -> void:
	_status.text = "CODE REFUSE"
	_status.add_theme_color_override("font_color", Color(1.0, 0.30, 0.35))
	_code.select_all()
	_code.call_deferred("grab_focus")


func infinite_lives_enabled() -> bool:
	return _infinite != null and _infinite.button_pressed


func god_mode_enabled() -> bool:
	return infinite_lives_enabled()


func selected_stage() -> int:
	return clampi(int(_stage.value), 1, 50) if _stage != null else 1
