## hud3d.gd — HUD 2D (CanvasLayer/Control) par-dessus la scène 3D. Score/temps en LED rouge
## 7-segments, vies en sphères métal, annonces (titre/ready/pause/gameover/win/démo). Fidélité Amiga.
extends Control

const PerformanceMedals := preload("res://core/performance_medals.gd")
const Cosmetics := preload("res://core/cosmetics.gd")

var game = null   # injecté par main3d.gd
var demo := false
var editor_active := false
var campaign_mode := "official"
var title_selection := "episode1"
var official_count := 50
var generated_count := 50
var personal_count := 0
var episode_two_available := false
var episode_three_available := false
var daily_id := ""
var daily_best_score := 0
var daily_best_stage := 0
var daily_attempts := 0
var daily_streak := 0
var daily_cleared := false
var daily_online_status := ""
var options_open := false
var data_options_open := false
var cosmetics_open := false
var cosmetics_status := ""
var cosmetic_ball_skin := 0
var cosmetic_paddle_skin := 0
var cosmetic_owned_ball: Array = [0]
var cosmetic_owned_paddle: Array = [0]
var local_telemetry_enabled := false
var local_telemetry_count := 0
var local_telemetry_status := ""
var difficulty := 1
var render_quality := 1
var touch_controls := "simple"
var reduced_fx := false
var color_mode := "standard"
var hud_size := "normal"
var sound_enabled := true
var haptics_enabled := true
var touch_mode := false
var touch_boost_active := false
var full_game_unlocked := false
var editor_unlocked := false
var free_stage_count := 5
var paywall_open := false
var paywall_kind := ""
var paywall_message := ""
var store_message := ""
var paywall_buy_label := "ACHETER"
var paywall_restore_label := "RESTAURER"
var paywall_buy_enabled := true
var demo_completion_celebrating := false
var tutorial_open := false
var tutorial_mode := false
var tutorial_step := 0
var tutorial_complete := false
var tutorial_failed := false
var tutorial_elapsed_ms := 0
var onboarding_summary := ""
var game_layout_mode := "portrait"
var layout_toggle_visible := false
var orientation_pref := "neutral"
var orientation_hint := ""
var resume_available := false
var resume_stage := 1
var resume_mode := ""
var profile_level := 1
var profile_best_stage := 0
var profile_shards := 0
var profile_medals := 0
var profile_chapter := 1
var profile_chapter_count := 13
var profile_best_score := 0
var chapter_map_open := false
var chapter_map_mode := "generated"
var chapter_map_total_stages := 50
var chapter_map_selected := 1
var chapter_map_chapters: Array = []
var progression_notice := ""
var medal_toast_title := ""
var medal_toast_detail := ""
var medal_toast_t := 0.0
var admin_available := false
var admin_active := false
var _font: Font
var _fontB: Font           # variante GRASSE pour le logo titre
var _titleWide: Texture2D
var _titlePortrait: Texture2D
var _titleArt: Texture2D   # fallback synthwave de l'écran titre (SVG importé)
const VERSION := "BUILD 147"
const MOBILE_ACTION_H := 44.0   # cible tactile confortable en points CSS / logical pixels
var _bootMs: int = -1       # horodatage 1er rendu → écran de chargement le temps que les reflets se remplissent
var _scoreShown := 0        # score interpolé (cascade vers game.score)
var _scorePopT := 0.0       # timer du pop de score (0 = idle, >0 = animation scale/flash)

const _SEG := [63, 6, 91, 79, 102, 109, 125, 7, 127, 111]  # masques 0..9 (a..g = bits 1..64)

func _ready() -> void:
	_font = ThemeDB.fallback_font
	var fb := FontVariation.new()
	fb.base_font = ThemeDB.fallback_font
	fb.variation_embolden = 0.85   # logo GRAS
	_fontB = fb
	set_anchors_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	if ResourceLoader.exists("res://assets/appstore/ricochey_title_wide.png"):
		_titleWide = load("res://assets/appstore/ricochey_title_wide.png")
	if ResourceLoader.exists("res://assets/appstore/ricochey_title_portrait.png"):
		_titlePortrait = load("res://assets/appstore/ricochey_title_portrait.png")
	if ResourceLoader.exists("res://title_art.svg"):
		_titleArt = load("res://title_art.svg")

func _process(dt: float) -> void:
	# SCORE cascade : interpole vers game.score (pop si gain) — juice sur le compteur LED.
	if game != null:
		if int(game.score) < _scoreShown and String(game.status) in ["title", "intro", "ready"]:
			_scoreShown = int(game.score)   # nouvelle partie/reprise : ne jamais garder le score du run précédent
		var target := int(game.score) if game.score > _scoreShown else _scoreShown
		if int(game.score) > _scoreShown:
			_scorePopT = 0.22   # déclenche le pop à chaque gain
		_scoreShown += ceili(float(target - _scoreShown) * (1.0 - exp(-dt * 12.0)))
		_scoreShown = clampi(_scoreShown, 0, game.score)
	_scorePopT = maxf(0.0, _scorePopT - dt)
	queue_redraw()

func _led_w(n: int, h: float) -> float:
	return float(n) * (h * 0.58 + h * 0.30)

## Largeur d'une chaîne avec la police grasse (pour aligner à droite le combo).
func _str_w(text: String, h: int) -> float:
	return _fontB.get_string_size(text, h).x

func _draw_led(px: float, py: float, text: String, h: float, col: Color) -> void:
	var w := h * 0.58
	var th := maxf(1.5, h * 0.16)
	var gap := h * 0.30
	var cx := px
	var dim := Color(col.r, col.g, col.b, 0.10)
	for ch in text:
		if ch < "0" or ch > "9":
			cx += w + gap
			continue
		var m: int = _SEG[ch.to_int()]
		var x0 := cx
		var y0 := py
		var ym := py + h * 0.5
		var y1 := py + h
		var segs := [
			[Vector2(x0, y0), Vector2(x0 + w, y0)], [Vector2(x0 + w, y0), Vector2(x0 + w, ym)],
			[Vector2(x0 + w, ym), Vector2(x0 + w, y1)], [Vector2(x0, y1), Vector2(x0 + w, y1)],
			[Vector2(x0, ym), Vector2(x0, y1)], [Vector2(x0, y0), Vector2(x0, ym)],
			[Vector2(x0, ym), Vector2(x0 + w, ym)],
		]
		for i in range(7):
			var on := (m & (1 << i)) != 0
			draw_line(segs[i][0], segs[i][1], col if on else dim, th)
		cx += w + gap

## Mini BILLE CHROME (assortie à la balle du jeu) pour une vie : halo néon + corps métal dégradé + reflet.
func _orb(c: Vector2, r: float, col: Color) -> void:
	draw_circle(c, r * 1.55, Color(0.40, 0.65, 1.0, 0.16))                    # halo néon
	draw_circle(c, r, Color(0.05, 0.07, 0.13))                               # bord sombre
	draw_circle(c, r * 0.92, Color(0.42, 0.52, 0.74))                        # corps métal
	draw_circle(c + Vector2(0, r * 0.34), r * 0.72, Color(0.15, 0.22, 0.42)) # bas plus sombre (volume)
	draw_circle(c + Vector2(-r * 0.32, -r * 0.36), r * 0.44, Color(0.88, 0.94, 1.0))  # reflet
	draw_circle(c + Vector2(-r * 0.34, -r * 0.38), r * 0.18, Color(1, 1, 1))          # point lumineux

func _theme() -> Color:
	if game != null and String(game.status) in ["title", "intro"]:
		return Color.from_hsv(0.56, 0.86, 1.0)
	var blok: int = (maxi(1, game.stage()) - 1) / 4
	return Color.from_hsv(fmod(float(blok) * 0.137 + 0.58, 1.0), 0.62, 0.95)

func _hud_k() -> float:
	return 1.24 if hud_size == "large" else 1.0

func _danger() -> Color:
	return Color(1.0, 0.62, 0.10) if color_mode == "assist" else Color(1.0, 0.30, 0.40)

## Texte centré horizontalement à la position y (baseline), taille h.
func _ctext(sz: Vector2, text: String, y: float, h: int, col: Color) -> void:
	draw_string(_font, Vector2(0, y), text, HORIZONTAL_ALIGNMENT_CENTER, sz.x, h, col)

## Texte NÉON centré (police grasse) : halo dessiné main (copies décalées) + cœur net par-dessus.
func _neon(sz: Vector2, text: String, y: float, h: int, core: Color, glow: Color) -> void:
	for fr: float in [0.07, 0.045, 0.025]:
		var o: float = fr * float(h)
		for k in range(8):
			var a := TAU * float(k) / 8.0
			draw_string(_fontB, Vector2(cos(a) * o, y + sin(a) * o), text, HORIZONTAL_ALIGNMENT_CENTER, sz.x, h, Color(glow.r, glow.g, glow.b, 0.13))
	draw_string(_fontB, Vector2(0, y), text, HORIZONTAL_ALIGNMENT_CENTER, sz.x, h, core)

func _draw_cover_texture(tex: Texture2D, sz: Vector2, tint := Color(1, 1, 1, 1)) -> void:
	if tex == null:
		return
	var ts := tex.get_size()
	if ts.x <= 0.0 or ts.y <= 0.0 or sz.x <= 0.0 or sz.y <= 0.0:
		return
	var k := maxf(sz.x / ts.x, sz.y / ts.y)
	var ds := ts * k
	var pos := (sz - ds) * 0.5
	draw_texture_rect(tex, Rect2(pos, ds), false, tint)

## Écran d'OVERLAY stylisé (pause/game over/win) : voile sombre + bandeau NÉON + score/stage +
## sous-titre pulsé « TAP POUR REJOUER ». Cohérent avec l'écran titre (même look néon).
## `stage_reached` : -1 = pas affiché (pause) ; sinon stage atteint (game over/win).
func _draw_overlay(sz: Vector2, title: String, core: Color, glow: Color, stage_reached: int) -> void:
	# VOILE sombre plein écran (la scène 3D reste visible en transparence derrière).
	draw_rect(Rect2(Vector2.ZERO, sz), Color(0, 0, 0, 0.62), true)
	var t: float = game.time
	var is_win: bool = title == "ULTIMATE LIGHT"
	var is_pause: bool = title == "PAUSE"
	# BANDEAU NÉON centré.
	_neon(sz, title, sz.y * 0.42, int(sz.x * (0.115 if not is_win else 0.095)), core, glow)
	# SOUS-TITRE : score + stage atteint (game over/win), ou indication (pause).
	if not is_pause:
		var sc := "SCORE %d" % game.score
		_ctext(sz, sc, sz.y * 0.52, int(sz.x * 0.060), Color(0.9, 0.92, 1.0))
		if stage_reached > 0:
			var slabel := "STAGE %d" % stage_reached
			_ctext(sz, slabel, sz.y * 0.57, int(sz.x * 0.045), Color(0.7, 0.78, 0.92))
		if progression_notice != "":
			_ctext(sz, progression_notice, sz.y * 0.625, int(clampf(sz.x * 0.035, 15.0, 28.0)), Color(1.0, 0.84, 0.28))
	# Sous-texte PULSÉ (rejouer / reprendre).
	var pulse := 0.55 + 0.45 * sin(t * 3.5)
	var sub := terminal_prompt(title)
	_ctext(sz, sub, sz.y * (0.70 if not is_pause and progression_notice != "" else 0.66), int(sz.x * 0.058), Color(1, 1, 1, pulse))

func terminal_prompt(title: String) -> String:
	if title == "PAUSE":
		return "TAP POUR REPRENDRE"
	if title == "ULTIMATE LIGHT" and demo_completion_celebrating:
		return "TOUCHE POUR LA SUITE"
	return "TAP POUR REJOUER"

## ÉCRAN TITRE : synthwave 80s par-dessus la scène 3D live, avec menus larges et lisibles.
func _draw_title(sz: Vector2) -> void:
	var t: float = game.time
	var compact := _title_compact(sz)
	var cyan := Color(0.05, 0.94, 1.0)
	var magenta := Color(1.0, 0.10, 0.76)
	var violet := Color(0.58, 0.25, 1.0)
	var gold := Color(1.0, 0.78, 0.22)
	var art: Texture2D = _titlePortrait if sz.y > sz.x * 1.08 else _titleWide
	if art != null:
		_draw_cover_texture(art, sz)
		draw_rect(Rect2(Vector2.ZERO, sz), Color(0.0, 0.0, 0.018, 0.12), true)
		draw_rect(Rect2(Vector2.ZERO, Vector2(sz.x, sz.y * (0.34 if compact else 0.31))), Color(0.0, 0.0, 0.018, 0.44), true)
		draw_rect(Rect2(Vector2(0, sz.y * 0.69), Vector2(sz.x, sz.y * 0.31)), Color(0.0, 0.0, 0.014, 0.44), true)
	else:
		draw_rect(Rect2(Vector2.ZERO, sz), Color(0.002, 0.003, 0.018, 0.62), true)
		draw_rect(Rect2(Vector2.ZERO, Vector2(sz.x, sz.y * 0.26)), Color(0.0, 0.0, 0.018, 0.76), true)
		draw_rect(Rect2(Vector2(0, sz.y * 0.80), Vector2(sz.x, sz.y * 0.20)), Color(0.0, 0.0, 0.014, 0.82), true)
	if art == null and _titleArt != null:
		var art_h := sz.y * 1.08
		var art_w := art_h * 1080.0 / 1920.0
		var art_r := Rect2(Vector2((sz.x - art_w) * 0.5, sz.y * 0.08), Vector2(art_w, art_h))
		draw_texture_rect(_titleArt, art_r, false, Color(1, 1, 1, 0.16))
	var horizon := sz.y * 0.49
	for i in range(9):
		var k := float(i) / 8.0
		var yy := lerpf(horizon, sz.y * 0.985, k * k)
		var col := cyan.lerp(magenta, k)
		draw_line(Vector2(sz.x * (0.06 + k * 0.06), yy), Vector2(sz.x * (0.94 - k * 0.06), yy), Color(col.r, col.g, col.b, 0.07 - k * 0.035), 1.0 + k * 1.4)
	for side in [-1.0, -0.66, -0.33, 0.0, 0.33, 0.66, 1.0]:
		var x0 := sz.x * 0.5
		var x1 := sz.x * (0.5 + float(side) * 0.49)
		var col2 := cyan if side <= 0.0 else magenta
		draw_line(Vector2(x0, horizon), Vector2(x1, sz.y * 0.995), Color(col2.r, col2.g, col2.b, 0.055), 1.2)
	for i in range(6):
		var yscan := fmod(t * 48.0 + float(i) * 72.0, sz.y)
		draw_line(Vector2(0, yscan), Vector2(sz.x, yscan), Color(0.7, 0.95, 1.0, 0.028), 1.0)
	draw_line(Vector2(sz.x * 0.08, sz.y * 0.095), Vector2(sz.x * 0.92, sz.y * 0.095), Color(cyan.r, cyan.g, cyan.b, 0.34), 2.0)
	draw_line(Vector2(sz.x * 0.20, sz.y * 0.225), Vector2(sz.x * 0.80, sz.y * 0.225), Color(magenta.r, magenta.g, magenta.b, 0.32), 2.0)
	var logo_h := int(clampf(minf(sz.x * (0.155 if compact else 0.130), sz.y * (0.090 if compact else 0.150)), 44.0 if compact else 54.0, 82.0 if compact else 122.0))
	var logo_y := _safe_top(sz) + clampf(sz.y * 0.115, 58.0, 96.0) if compact else sz.y * 0.165
	draw_string(_fontB, Vector2(-5.0, logo_y + 2.0), "RICOCHEY", HORIZONTAL_ALIGNMENT_CENTER, sz.x, logo_h, Color(cyan.r, cyan.g, cyan.b, 0.30))
	draw_string(_fontB, Vector2(5.0, logo_y - 2.0), "RICOCHEY", HORIZONTAL_ALIGNMENT_CENTER, sz.x, logo_h, Color(magenta.r, magenta.g, magenta.b, 0.34))
	_neon(sz, "RICOCHEY", logo_y, logo_h, Color(0.98, 1.0, 1.0), Color(0.22, 1.55, 2.25))
	var bar_y := logo_y + float(logo_h) * 0.28
	draw_line(Vector2(sz.x * 0.28, bar_y), Vector2(sz.x * 0.72, bar_y), Color(violet.r, violet.g, violet.b, 0.38), 2.0)
	draw_line(Vector2(sz.x * 0.36, bar_y + 8.0), Vector2(sz.x * 0.64, bar_y + 8.0), Color(gold.r, gold.g, gold.b, 0.30), 1.0)
	var profile_text := "NIV %d  ·  RECORD S%d  ·  %d ECLATS" % [profile_level, profile_best_stage, profile_shards]
	var profile_y := bar_y + clampf(float(logo_h) * 0.43, 29.0, 43.0)
	_ctext(sz, profile_text, profile_y, int(clampf(minf(sz.x, sz.y) * 0.025, 13.0, 20.0)), Color(0.84, 0.92, 1.0, 0.92))
	var chapter_label := "CH INF" if campaign_mode == "infinite" else ("CH —" if profile_chapter_count <= 0 else "CH %d/%d" % [profile_chapter, profile_chapter_count])
	var chapter_text := "MED %d  ·  %s  ·  BEST %d" % [profile_medals, chapter_label, profile_best_score]
	_ctext(sz, chapter_text, profile_y + clampf(minf(sz.x, sz.y) * 0.033, 18.0, 27.0), int(clampf(minf(sz.x, sz.y) * 0.021, 12.0, 17.0)), Color(1.0, 0.78, 0.28, 0.90))
	_draw_title_mode_buttons(sz)
	var version_layout := title_version_layout(sz)
	if bool(version_layout.get("visible", false)):
		_ctext(
			sz,
			VERSION,
			float(version_layout.get("baseline", 0.0)),
			int(version_layout.get("height", 11)),
			Color(0.62, 0.72, 0.88, 0.58)
		)
	if demo:
		_ctext(sz, "DÉMO", sz.y * 0.060, int(clampf(sz.x * 0.034, 14.0, 22.0)), Color(1, 1, 0.3))

func _safe_bottom(sz: Vector2) -> float:
	var safe := DisplayServer.get_display_safe_area()
	var b := minf(sz.y, float(safe.position.y + safe.size.y))
	return sz.y if safe.size.y <= 0 or b <= 0.0 else b

func _safe_top(_sz: Vector2) -> float:
	var safe := DisplayServer.get_display_safe_area()
	return maxf(14.0, float(safe.position.y) + 12.0)

func _title_grid(sz: Vector2) -> bool:
	return not _title_compact(sz) and not _phone_landscape(sz) and sz.x >= 720.0 and sz.y >= 430.0

func _touch_ui() -> bool:
	var os_name := OS.get_name()
	return touch_mode or OS.has_feature("web") or os_name == "iOS" or os_name == "Android"

func _native_ios() -> bool:
	return OS.get_name() == "iOS"

func _native_mobile() -> bool:
	var os_name := OS.get_name()
	return os_name == "iOS" or os_name == "Android"

func _touch_small_controls(sz: Vector2) -> bool:
	return _touch_ui() and minf(sz.x, sz.y) < 820.0

func _ios_title_scale(sz: Vector2) -> float:
	if not _native_ios():
		return 1.0
	return 1.08 if sz.y > sz.x else 1.06

func _phone_landscape(sz: Vector2) -> bool:
	if _native_mobile():
		return sz.x > sz.y * 1.15 and minf(sz.x, sz.y) < 1550.0
	# Même composition compacte dans une fenêtre desktop très basse : le joueur peut forcer
	# Horizontal/vertical sur PC/Mac sans faire sortir les options de l'écran.
	return sz.x > sz.y and sz.y < 620.0 and sz.x < 1400.0

func _title_compact(sz: Vector2) -> bool:
	if _native_mobile():
		return sz.y > sz.x * 1.15 and minf(sz.x, sz.y) < 1550.0
	return _touch_ui() and sz.x < 820.0 and sz.y > sz.x * 1.15

func _compact_title_cap(sz: Vector2, css_cap: float, native_cap: float, margin: float) -> float:
	var cap := native_cap if _native_mobile() else css_cap
	return minf(cap, sz.x - margin)

func _compact_mode_h(sz: Vector2) -> float:
	return clampf(sz.y * 0.066, 58.0, 88.0)

func _compact_play_h(sz: Vector2) -> float:
	return clampf(sz.y * 0.062, 58.0, 82.0)

func _compact_secondary_h(sz: Vector2) -> float:
	return clampf(sz.y * 0.050, 46.0, 66.0)

func _compact_choice_h(sz: Vector2) -> float:
	return clampf(sz.y * 0.046, 44.0, 64.0)

func _mobile_web_bottom(sz: Vector2) -> float:
	var b := _safe_bottom(sz)
	if _title_compact(sz):
		var reserve := clampf(sz.y * 0.118, 86.0, 126.0) if OS.has_feature("web") else clampf(sz.y * 0.032, 18.0, 34.0)
		b -= reserve
	return maxf(_safe_top(sz) + 360.0, b)

func _mobile_game_bottom(sz: Vector2) -> float:
	var b := _safe_bottom(sz)
	if _touch_small_controls(sz):
		b -= 1.0
	return b

func editor_button_rect(sz: Vector2) -> Rect2:
	if _touch_small_controls(sz):
		var h := MOBILE_ACTION_H
		return Rect2(Vector2(8.0, _mobile_game_bottom(sz) - h), Vector2(96.0, h))
	var y := _safe_bottom(sz) - 68.0
	return Rect2(Vector2(16.0, y), Vector2(138.0, 52.0))

func title_editor_button_rect(sz: Vector2) -> Rect2:
	return _title_secondary_button_rect(2, sz)

func quit_button_rect(sz: Vector2) -> Rect2:
	if _touch_small_controls(sz):
		var w := 70.0
		var h := MOBILE_ACTION_H
		return Rect2(Vector2(sz.x - w - 8.0, _mobile_game_bottom(sz) - h), Vector2(w, h))
	var y := _safe_bottom(sz) - 68.0
	return Rect2(Vector2(maxf(170.0, sz.x - 132.0), y), Vector2(116.0, 52.0))

func pause_button_rect(sz: Vector2) -> Rect2:
	var h := MOBILE_ACTION_H if _touch_small_controls(sz) else 48.0
	var w := 78.0 if _touch_small_controls(sz) else 108.0
	var gap := 8.0 if _touch_small_controls(sz) else 12.0
	var x := sz.x * 0.5 - w - gap * 0.5
	return Rect2(Vector2(x, _mobile_game_bottom(sz) - h), Vector2(w, h))

func boost_button_rect(sz: Vector2) -> Rect2:
	var h := MOBILE_ACTION_H if _touch_small_controls(sz) else 48.0
	var w := 78.0 if _touch_small_controls(sz) else 108.0
	var gap := 8.0 if _touch_small_controls(sz) else 12.0
	var x := sz.x * 0.5 + gap * 0.5
	return Rect2(Vector2(x, _mobile_game_bottom(sz) - h), Vector2(w, h))

func game_action_row_top(sz: Vector2) -> float:
	return minf(
		minf(editor_button_rect(sz).position.y, quit_button_rect(sz).position.y),
		minf(pause_button_rect(sz).position.y, boost_button_rect(sz).position.y)
	)

func game_score_rect(sz: Vector2, digits: int) -> Rect2:
	var sch := sz.y * 0.050 * _hud_k()
	var safe_bottom := _safe_bottom(sz)
	var score_y := minf(safe_bottom - sz.y * 0.090, sz.y * 0.905)
	if touch_mode:
		score_y = minf(score_y, game_action_row_top(sz) - sch - 30.0)
	var width := _led_w(maxi(1, digits), sch)
	return Rect2(Vector2((sz.x - width) * 0.5, score_y), Vector2(width, sch))

func title_mode_button_rect(which: String, sz: Vector2) -> Rect2:
	if _phone_landscape(sz):
		var gap0 := 7.0
		var h0 := 42.0 * _ios_title_scale(sz)
		var w0 := minf(280.0, (sz.x - 72.0 - gap0) * 0.5)
		var total_w0 := w0 * 2.0 + gap0
		var x00 := (sz.x - total_w0) * 0.5
		var play0 := title_play_button_rect(sz)
		var y00 := maxf(_safe_top(sz) + 118.0, play0.position.y - (h0 * 2.0 + gap0 + 10.0))
		var idx0: int = int({"episode1": 0, "episode2": 1, "episode3": 2, "infinite": 3}.get(which, 0))
		return Rect2(Vector2(x00 + float(idx0 % 2) * (w0 + gap0), y00 + float(idx0 / 2) * (h0 + gap0)), Vector2(w0, h0))
	if _title_grid(sz):
		var gap := clampf(sz.x * 0.016, 14.0, 22.0)
		var h := clampf(sz.y * 0.112, 74.0, 92.0)
		var margin := clampf(sz.x * 0.075, 44.0, 118.0)
		var w := minf(520.0, (sz.x - margin * 2.0 - gap) * 0.5)
		var total_w := w * 2.0 + gap
		var x0 := (sz.x - total_w) * 0.5
		var play := title_play_button_rect(sz)
		var y0 := play.position.y - (h * 2.0 + gap + clampf(sz.y * 0.024, 14.0, 22.0))
		y0 = maxf(sz.y * 0.335, y0)
		var idx: int = int({"episode1": 0, "episode2": 1, "episode3": 2, "infinite": 3}.get(which, 0))
		return Rect2(Vector2(x0 + float(idx % 2) * (w + gap), y0 + float(idx / 2) * (h + gap)), Vector2(w, h))
	var gap2 := clampf(sz.y * 0.008, 6.0, 9.0) if _title_compact(sz) else 9.0
	var h2 := (clampf(sz.y * 0.052, 42.0, 48.0) if _title_compact(sz) else 52.0) * _ios_title_scale(sz)
	var w2 := minf(380.0, sz.x - 44.0)
	var x := maxf(16.0, (sz.x - w2) * 0.5)
	var idx2: int = int({"episode1": 0, "episode2": 1, "episode3": 2, "infinite": 3}.get(which, 0))
	if _title_compact(sz):
		w2 = _compact_title_cap(sz, 430.0, 1120.0, 44.0)
		x = maxf(14.0, (sz.x - w2) * 0.5)
		h2 = _compact_mode_h(sz)
		gap2 = clampf(sz.y * 0.010, 8.0, 14.0)
		var total_h := h2 * 4.0 + gap2 * 3.0
		var play := title_play_button_rect(sz)
		var y0 := play.position.y - total_h - clampf(sz.y * 0.020, 12.0, 18.0)
		y0 = maxf(_safe_top(sz) + clampf(sz.y * 0.235, 168.0, 286.0), y0)
		return Rect2(Vector2(x, y0 + float(idx2) * (h2 + gap2)), Vector2(w2, h2))
	return Rect2(Vector2(x, title_play_button_rect(sz).position.y - 258.0 + float(idx2) * (h2 + gap2)), Vector2(w2, h2))

func title_daily_button_rect(sz: Vector2) -> Rect2:
	var first_mode := title_mode_button_rect("episode1", sz)
	var h := clampf(first_mode.size.y * 0.52, 38.0, 48.0)
	var w := minf(520.0, sz.x - 44.0)
	if _title_compact(sz):
		w = minf(first_mode.size.x, _compact_title_cap(sz, 430.0, 1120.0, 44.0))
	elif _phone_landscape(sz):
		w = minf(360.0, sz.x - 72.0)
	elif not _title_grid(sz):
		w = minf(420.0, first_mode.size.x)
	var gap := clampf(sz.y * 0.014, 8.0, 13.0)
	return Rect2(Vector2((sz.x - w) * 0.5, first_mode.position.y - h - gap), Vector2(w, h))

func options_button_rect(sz: Vector2) -> Rect2:
	if _touch_small_controls(sz):
		var w := 96.0
		var h := 36.0
		return Rect2(Vector2(sz.x - w - 10.0, _mobile_web_bottom(sz) - h), Vector2(w, h))
	return Rect2(Vector2(maxf(170.0, sz.x - 154.0), _safe_bottom(sz) - 68.0), Vector2(138.0, 52.0))

func title_options_button_rect(sz: Vector2) -> Rect2:
	return _title_secondary_button_rect(3, sz)

func title_tutorial_button_rect(sz: Vector2) -> Rect2:
	return _title_secondary_button_rect(0, sz)

func title_map_button_rect(sz: Vector2) -> Rect2:
	return _title_secondary_button_rect(1, sz)

func title_layout_button_rect(sz: Vector2) -> Rect2:
	var h := clampf(sz.y * 0.062, 44.0, 54.0)
	var w := clampf(sz.x * 0.185, 172.0, 236.0)
	var margin := clampf(sz.x * 0.018, 16.0, 28.0)
	var y := _safe_top(sz)
	# Sur une fenêtre desktop étroite, le logo occupe toute la largeur : on place
	# le petit pictogramme sous les informations de profil pour ne jamais le barrer.
	if sz.x < 620.0 and sz.y > sz.x * 1.15:
		y += clampf(sz.y * 0.17, 126.0, 170.0)
	return Rect2(Vector2(sz.x - w - margin, y), Vector2(w, h))

func _title_primary_full_rect(sz: Vector2) -> Rect2:
	if _phone_landscape(sz):
		var w0 := minf(280.0, sz.x - 120.0)
		var h0 := 42.0 * _ios_title_scale(sz)
		var y0 := _safe_bottom(sz) - _title_secondary_h(sz) - 8.0 - h0
		return Rect2(Vector2((sz.x - w0) * 0.5, y0), Vector2(w0, h0))
	if _title_compact(sz):
		var w2 := _compact_title_cap(sz, 330.0, 780.0, 92.0)
		var h2 := _compact_play_h(sz)
		var y2 := _mobile_web_bottom(sz) - _title_secondary_h(sz) - clampf(sz.y * 0.016, 12.0, 18.0) - h2
		return Rect2(Vector2((sz.x - w2) * 0.5, y2), Vector2(w2, h2))
	var safe_bottom := _safe_bottom(sz)
	var w := clampf(sz.x * 0.34, 260.0, 430.0)
	var h := clampf(sz.y * 0.074, 54.0, 66.0)
	var y := safe_bottom - h - clampf(sz.y * 0.118, 78.0, 108.0)
	return Rect2(Vector2((sz.x - w) * 0.5, y), Vector2(w, h))

func title_play_button_rect(sz: Vector2) -> Rect2:
	var full := _title_primary_full_rect(sz)
	if not resume_available:
		return full
	var gap := 10.0
	return Rect2(full.position, Vector2((full.size.x - gap) * 0.5, full.size.y))

func title_new_button_rect(sz: Vector2) -> Rect2:
	var full := _title_primary_full_rect(sz)
	if not resume_available:
		return Rect2(full.end, Vector2.ZERO)
	var gap := 10.0
	var half_w := (full.size.x - gap) * 0.5
	return Rect2(Vector2(full.position.x + half_w + gap, full.position.y), Vector2(half_w, full.size.y))

func _title_secondary_gap(sz: Vector2) -> float:
	return clampf(sz.x * 0.018, 6.0, 8.0) if _title_compact(sz) else 10.0

func _title_secondary_h(sz: Vector2) -> float:
	if _phone_landscape(sz):
		return 36.0 * _ios_title_scale(sz)
	return _compact_secondary_h(sz) if _title_compact(sz) else clampf(sz.y * 0.054, 40.0, 48.0) * _ios_title_scale(sz)

func _title_secondary_button_rect(idx: int, sz: Vector2) -> Rect2:
	var row := _title_secondary_row(sz)
	var gap := _title_secondary_gap(sz)
	return Rect2(Vector2(row.x + float(idx) * (row.z + gap), row.y), Vector2(row.z, row.w))

func _title_secondary_row(sz: Vector2) -> Vector4:
	var safe_bottom := _mobile_web_bottom(sz) if (_title_compact(sz) or _phone_landscape(sz)) else _safe_bottom(sz)
	var gap := _title_secondary_gap(sz)
	var h := _title_secondary_h(sz)
	var total := minf(_compact_title_cap(sz, 500.0, 980.0, 64.0) if (_title_compact(sz) or _phone_landscape(sz)) else 620.0, sz.x - (42.0 if _title_compact(sz) else 36.0))
	var w := (total - gap * 3.0) / 4.0
	var x := (sz.x - total) * 0.5
	var y := safe_bottom - h if _title_compact(sz) else safe_bottom - h - (8.0 if _phone_landscape(sz) else clampf(sz.y * 0.032, 18.0, 30.0))
	return Vector4(x, y, w, h)

func title_version_layout(sz: Vector2) -> Dictionary:
	var height := int(clampf(minf(sz.x, sz.y) * 0.018, 11.0, 15.0))
	var secondary := _title_secondary_row(sz)
	var primary := _title_primary_full_rect(sz)
	var baseline := secondary.y - 4.0
	var top := baseline - float(height)
	var visible := top >= primary.end.y + 3.0
	return {
		"visible": visible,
		"baseline": baseline,
		"height": height,
		"rect": Rect2(Vector2(0.0, top), Vector2(sz.x, float(height) + 2.0)) if visible else Rect2(),
	}

func option_choice_rect(which: String, sz: Vector2) -> Rect2:
	if _title_compact(sz) or _phone_landscape(sz):
		var gap2 := 6.0
		var h2 := _compact_choice_h(sz) if _title_compact(sz) else 34.0
		var total := _compact_title_cap(sz, 500.0, 940.0, 56.0)
		var w2 := (total - gap2 * 2.0) / 3.0
		var x2 := (sz.x - total) * 0.5
		var idx2: int = int({"easy": 0, "normal": 1, "hard": 2}.get(which, 1))
		var y2 := title_play_button_rect(sz).position.y - h2 - 8.0
		return Rect2(Vector2(x2 + float(idx2) * (w2 + gap2), y2), Vector2(w2, h2))
	var gap := 8.0
	var w := minf(118.0, (sz.x - 56.0) / 3.0)
	var x := maxf(16.0, (sz.x - (w * 3.0 + gap * 2.0)) * 0.5)
	var idx: int = int({"easy": 0, "normal": 1, "hard": 2}.get(which, 1))
	return Rect2(Vector2(x + float(idx) * (w + gap), _safe_bottom(sz) - 357.0), Vector2(w, 42.0))

func quality_choice_rect(which: String, sz: Vector2) -> Rect2:
	if _title_compact(sz) or _phone_landscape(sz):
		var gap2 := 7.0
		var h2 := _compact_choice_h(sz) if _title_compact(sz) else 34.0
		var total := _compact_title_cap(sz, 500.0, 940.0, 56.0)
		var w2 := (total - gap2) * 0.5
		var x2 := (sz.x - total) * 0.5
		var idx2: int = int({"weak": 0, "strong": 1}.get(which, 1))
		var opt := option_choice_rect("easy", sz)
		return Rect2(Vector2(x2 + float(idx2) * (w2 + gap2), opt.position.y - h2 - 7.0), Vector2(w2, h2))
	var gap := 10.0
	var total_w := minf(360.0, sz.x - 56.0)
	var w := (total_w - gap) * 0.5
	var x := maxf(16.0, (sz.x - total_w) * 0.5)
	var idx: int = int({"weak": 0, "strong": 1}.get(which, 1))
	return Rect2(Vector2(x + float(idx) * (w + gap), _safe_bottom(sz) - 457.0), Vector2(w, 42.0))

func controls_choice_rect(which: String, sz: Vector2) -> Rect2:
	var base := quality_choice_rect("weak", sz)
	var gap := 7.0 if (_title_compact(sz) or _phone_landscape(sz)) else 10.0
	var total := (quality_choice_rect("strong", sz).position.x + quality_choice_rect("strong", sz).size.x) - base.position.x
	var w := (total - gap) * 0.5
	var idx: int = int({"simple": 0, "classic": 1}.get(which, 0))
	return Rect2(Vector2(base.position.x + float(idx) * (w + gap), base.position.y - base.size.y - 7.0), Vector2(w, base.size.y))

func effects_choice_rect(which: String, sz: Vector2) -> Rect2:
	var base := controls_choice_rect("simple", sz)
	var gap := 7.0 if (_title_compact(sz) or _phone_landscape(sz)) else 10.0
	var total := (controls_choice_rect("classic", sz).position.x + controls_choice_rect("classic", sz).size.x) - base.position.x
	var w := (total - gap) * 0.5
	var idx: int = int({"comfort": 0, "neon": 1}.get(which, 1))
	return Rect2(Vector2(base.position.x + float(idx) * (w + gap), base.position.y - base.size.y - 7.0), Vector2(w, base.size.y))

func accessibility_choice_rect(which: String, sz: Vector2) -> Rect2:
	var base := effects_choice_rect("comfort", sz)
	var right := effects_choice_rect("neon", sz).end.x
	var gap := 5.0 if (_title_compact(sz) or _phone_landscape(sz)) else 6.0
	var total := right - base.position.x
	var w := (total - gap * 3.0) / 4.0
	var idx: int = int({"color_standard": 0, "color_assist": 1, "hud_normal": 2, "hud_large": 3}.get(which, 0))
	return Rect2(
		Vector2(base.position.x + float(idx) * (w + gap), base.position.y - base.size.y - 7.0),
		Vector2(w, base.size.y)
	)

func feedback_choice_rect(which: String, sz: Vector2) -> Rect2:
	var base := accessibility_choice_rect("color_standard", sz)
	var right := accessibility_choice_rect("hud_large", sz).end.x
	var gap := 7.0 if (_title_compact(sz) or _phone_landscape(sz)) else 10.0
	var total := right - base.position.x
	var w := (total - gap) * 0.5
	var idx: int = int({"sound_toggle": 0, "haptics_toggle": 1}.get(which, 0))
	return Rect2(
		Vector2(base.position.x + float(idx) * (w + gap), base.position.y - base.size.y - 7.0),
		Vector2(w, base.size.y)
	)

func _options_action_row_rect(sz: Vector2) -> Rect2:
	if _title_compact(sz) or _phone_landscape(sz):
		var opt := feedback_choice_rect("sound_toggle", sz)
		var total := _compact_title_cap(sz, 500.0, 940.0, 56.0)
		var h2 := _compact_choice_h(sz) if _title_compact(sz) else 34.0
		var x2 := (sz.x - total) * 0.5
		var y2 := maxf(opt.position.y - h2 - 7.0, _safe_top(sz) + 6.0)
		return Rect2(Vector2(x2, y2), Vector2(total, h2))
	var total_w := minf(360.0, sz.x - 56.0)
	var x := maxf(16.0, (sz.x - total_w) * 0.5)
	var feedback := feedback_choice_rect("sound_toggle", sz)
	var y := maxf(feedback.position.y - feedback.size.y - 7.0, _safe_top(sz) + 6.0)
	return Rect2(Vector2(x, y), Vector2(total_w, 42.0))

func _options_action_button_rect(index: int, sz: Vector2) -> Rect2:
	var row := _options_action_row_rect(sz)
	var gap := 5.0 if (_title_compact(sz) or _phone_landscape(sz)) else 8.0
	var count := 5 if admin_available else 4
	var width := (row.size.x - gap * float(count - 1)) / float(count)
	return Rect2(Vector2(row.position.x + float(clampi(index, 0, count - 1)) * (width + gap), row.position.y), Vector2(width, row.size.y))

func restore_button_rect(sz: Vector2) -> Rect2:
	return _options_action_button_rect(0, sz)

func cosmetics_options_button_rect(sz: Vector2) -> Rect2:
	return _options_action_button_rect(1, sz)

func data_options_button_rect(sz: Vector2) -> Rect2:
	return _options_action_button_rect(2, sz)

func admin_options_button_rect(sz: Vector2) -> Rect2:
	return _options_action_button_rect(3, sz)

func options_close_button_rect(sz: Vector2) -> Rect2:
	return _options_action_button_rect(4 if admin_available else 3, sz)

func options_panel_rect(sz: Vector2) -> Rect2:
	var restore_r := restore_button_rect(sz)
	var cosmetics_r := cosmetics_options_button_rect(sz)
	var data_r := data_options_button_rect(sz)
	var close_r := options_close_button_rect(sz)
	var hard_r := option_choice_rect("hard", sz)
	var weak_r := quality_choice_rect("weak", sz)
	var strong_r := quality_choice_rect("strong", sz)
	var comfort_r := effects_choice_rect("comfort", sz)
	var accessibility_r := accessibility_choice_rect("color_standard", sz)
	var feedback_r := feedback_choice_rect("sound_toggle", sz)
	var panel_left := minf(minf(minf(minf(minf(restore_r.position.x, cosmetics_r.position.x), data_r.position.x), close_r.position.x), hard_r.position.x), weak_r.position.x) - 14.0
	var panel_top := minf(minf(minf(minf(restore_r.position.y, cosmetics_r.position.y), data_r.position.y), close_r.position.y), minf(feedback_r.position.y, minf(accessibility_r.position.y, minf(comfort_r.position.y, minf(weak_r.position.y, strong_r.position.y))))) - 12.0
	var panel_right := maxf(maxf(maxf(maxf(maxf(restore_r.end.x, cosmetics_r.end.x), data_r.end.x), close_r.end.x), hard_r.end.x), strong_r.end.x) + 14.0
	var panel_bottom := hard_r.position.y + hard_r.size.y + 12.0
	var panel := Rect2(Vector2(panel_left, panel_top), Vector2(panel_right - panel_left, panel_bottom - panel_top))
	return panel.intersection(Rect2(Vector2(10.0, _safe_top(sz) + 6.0), Vector2(sz.x - 20.0, _mobile_web_bottom(sz) - _safe_top(sz) - 12.0)))


func cosmetics_panel_rect(sz: Vector2) -> Rect2:
	var top := _safe_top(sz) + 10.0
	var bottom := _mobile_web_bottom(sz) - 10.0
	var available_h := maxf(250.0, bottom - top)
	var target_h := 340.0 if _phone_landscape(sz) else 420.0
	var panel_h := minf(target_h, available_h)
	var panel_w := minf(720.0, sz.x - 24.0)
	return Rect2(Vector2((sz.x - panel_w) * 0.5, top + (available_h - panel_h) * 0.5), Vector2(panel_w, panel_h))


func _cosmetics_header_h(sz: Vector2) -> float:
	return 58.0 if _phone_landscape(sz) else 72.0


func _cosmetics_footer_h(sz: Vector2) -> float:
	return 50.0 if _phone_landscape(sz) else 58.0


func cosmetics_row_rect(kind: String, sz: Vector2) -> Rect2:
	var panel := cosmetics_panel_rect(sz)
	var gap := 7.0
	var available := panel.size.y - _cosmetics_header_h(sz) - _cosmetics_footer_h(sz) - gap
	var row_h := maxf(72.0, available * 0.5)
	var row_index := 0 if kind == Cosmetics.KIND_BALL else 1
	return Rect2(
		Vector2(panel.position.x + 12.0, panel.position.y + _cosmetics_header_h(sz) + float(row_index) * (row_h + gap)),
		Vector2(panel.size.x - 24.0, row_h)
	)


func cosmetic_card_rect(kind: String, index: int, sz: Vector2) -> Rect2:
	var row := cosmetics_row_rect(kind, sz)
	var count := Cosmetics.catalog(kind).size()
	if index < 0 or index >= count or count <= 0:
		return Rect2()
	var label_h := 17.0
	var gap := 4.0
	var width := (row.size.x - gap * float(count - 1)) / float(count)
	return Rect2(
		Vector2(row.position.x + float(index) * (width + gap), row.position.y + label_h),
		Vector2(width, maxf(44.0, row.size.y - label_h))
	)


func cosmetics_back_rect(sz: Vector2) -> Rect2:
	var panel := cosmetics_panel_rect(sz)
	var h := 36.0 if _phone_landscape(sz) else 42.0
	var w := minf(230.0, panel.size.x - 28.0)
	return Rect2(Vector2(panel.get_center().x - w * 0.5, panel.end.y - h - 8.0), Vector2(w, h))


func data_options_panel_rect(sz: Vector2) -> Rect2:
	var top := _safe_top(sz) + 12.0
	var bottom := _mobile_web_bottom(sz) - 12.0
	var available_h := maxf(190.0, bottom - top)
	var panel_h := minf(220.0 if _phone_landscape(sz) else 248.0, available_h)
	var panel_w := minf(440.0, sz.x - 36.0)
	return Rect2(Vector2((sz.x - panel_w) * 0.5, top + (available_h - panel_h) * 0.5), Vector2(panel_w, panel_h))

func data_toggle_rect(sz: Vector2) -> Rect2:
	var panel := data_options_panel_rect(sz)
	var height := 34.0 if _phone_landscape(sz) else 42.0
	var y := panel.position.y + (62.0 if _phone_landscape(sz) else 78.0)
	return Rect2(Vector2(panel.position.x + 14.0, y), Vector2(panel.size.x - 28.0, height))

func data_copy_rect(sz: Vector2) -> Rect2:
	var toggle := data_toggle_rect(sz)
	var gap := 8.0
	var width := (toggle.size.x - gap) * 0.5
	return Rect2(Vector2(toggle.position.x, toggle.end.y + 8.0), Vector2(width, toggle.size.y))

func data_clear_rect(sz: Vector2) -> Rect2:
	var copy := data_copy_rect(sz)
	return Rect2(Vector2(copy.end.x + 8.0, copy.position.y), copy.size)

func data_back_rect(sz: Vector2) -> Rect2:
	var copy := data_copy_rect(sz)
	var toggle := data_toggle_rect(sz)
	return Rect2(Vector2(toggle.position.x, copy.end.y + 8.0), toggle.size)

func tutorial_try_button_rect(sz: Vector2) -> Rect2:
	var w := minf(340.0, sz.x - 72.0)
	var h := 42.0 if _phone_landscape(sz) else (48.0 if _title_compact(sz) else 52.0)
	var x := (sz.x - w * 2.0 - 16.0) * 0.5
	if sz.x < 560.0:
		x = (sz.x - w) * 0.5
	var y := (_mobile_web_bottom(sz) - h) if _title_compact(sz) else (_safe_bottom(sz) - 92.0)
	if _phone_landscape(sz):
		y = _safe_bottom(sz) - h - 14.0
	return Rect2(Vector2(maxf(24.0, x), y), Vector2(w, h))

func tutorial_close_button_rect(sz: Vector2) -> Rect2:
	var w := minf(220.0, sz.x - 72.0)
	var h := 42.0 if _phone_landscape(sz) else (48.0 if _title_compact(sz) else 52.0)
	var try_r := tutorial_try_button_rect(sz)
	var x := try_r.position.x + try_r.size.x + 16.0
	if sz.x < 560.0:
		x = (sz.x - w) * 0.5
		return Rect2(Vector2(x, try_r.position.y - h - (10.0 if _title_compact(sz) else 12.0)), Vector2(w, h))
	return Rect2(Vector2(x, try_r.position.y), Vector2(w, h))

func tutorial_primary_button_rect(sz: Vector2) -> Rect2:
	var h := MOBILE_ACTION_H if _touch_small_controls(sz) else 52.0
	var w := minf(300.0, sz.x - 48.0)
	var y := _safe_bottom(sz) - h - 14.0
	if sz.x < 560.0:
		return Rect2(Vector2((sz.x - w) * 0.5, y), Vector2(w, h))
	var gap := 14.0
	var pair_w := minf(w, (sz.x - 64.0 - gap) * 0.5)
	var x := (sz.x - pair_w * 2.0 - gap) * 0.5
	return Rect2(Vector2(x, y), Vector2(pair_w, h))

func tutorial_secondary_button_rect(sz: Vector2) -> Rect2:
	var primary := tutorial_primary_button_rect(sz)
	if sz.x < 560.0:
		return Rect2(Vector2(primary.position.x, primary.position.y - primary.size.y - 10.0), primary.size)
	return Rect2(Vector2(primary.position.x + primary.size.x + 14.0, primary.position.y), primary.size)

func paywall_panel_rect(sz: Vector2) -> Rect2:
	var margin := 22.0
	var w := minf(560.0, sz.x - margin * 2.0)
	var h := minf(480.0, sz.y - margin * 2.0)
	return Rect2(Vector2((sz.x - w) * 0.5, (sz.y - h) * 0.5), Vector2(w, h))

func paywall_buy_rect(sz: Vector2) -> Rect2:
	var panel := paywall_panel_rect(sz)
	var compact := panel.size.y < 410.0
	var w := minf(420.0, panel.size.x - 28.0)
	var h := 44.0 if compact else 50.0
	var secondary := paywall_restore_rect(sz)
	return Rect2(Vector2((sz.x - w) * 0.5, secondary.position.y - h - (9.0 if compact else 12.0)), Vector2(w, h))

func paywall_restore_rect(sz: Vector2) -> Rect2:
	var panel := paywall_panel_rect(sz)
	var compact := panel.size.y < 410.0
	var gap := 12.0 if compact else 16.0
	var w := minf(200.0, (panel.size.x - 28.0 - gap) * 0.5)
	var h := 42.0 if compact else 46.0
	var x := (sz.x - (w * 2.0 + gap)) * 0.5
	var y := panel.end.y - h - (17.0 if compact else 22.0)
	return Rect2(Vector2(x, y), Vector2(w, h))

func paywall_close_rect(sz: Vector2) -> Rect2:
	var restore := paywall_restore_rect(sz)
	var gap := 12.0 if paywall_panel_rect(sz).size.y < 410.0 else 16.0
	return Rect2(Vector2(restore.end.x + gap, restore.position.y), restore.size)

func _draw_action_button(r: Rect2, text: String, accent: Color) -> void:
	draw_rect(r.grow(4.0), Color(accent.r, accent.g, accent.b, 0.045), true)
	draw_rect(r, Color(0.010, 0.017, 0.032, 0.90), true)
	draw_rect(r, Color(accent.r, accent.g, accent.b, 0.84), false, 2.0)
	draw_line(r.position + Vector2(8.0, 5.0), r.position + Vector2(r.size.x - 8.0, 5.0), Color(1.0, 1.0, 1.0, 0.24), 1.0)
	draw_line(r.position + Vector2(8.0, r.size.y - 5.0), r.position + Vector2(r.size.x - 8.0, r.size.y - 5.0), Color(accent.r, accent.g, accent.b, 0.18), 1.0)
	var max_h := maxf(18.0, r.size.y * 0.46 if _native_ios() else r.size.y * 0.42)
	var fit_h := r.size.x * 0.145 if text.length() >= 7 else max_h
	var h := int(clampf(minf(max_h, fit_h), 13.0, max_h))
	draw_string(_fontB, Vector2(r.position.x, r.position.y + r.size.y * 0.64), text, HORIZONTAL_ALIGNMENT_CENTER, r.size.x, h, Color(0.94, 0.98, 1.0))

## Grande hitbox conservée, mais pictogramme visuel réduit au strict minimum.
func layout_toggle_visual_rect(hit: Rect2, on_title := false) -> Rect2:
	var visual_w := 64.0 if on_title else 54.0
	var visual_h := 22.0 if on_title else 20.0
	var visual_x := hit.end.x - visual_w if on_title else hit.position.x + (hit.size.x - visual_w) * 0.5
	return Rect2(Vector2(visual_x, hit.position.y + (hit.size.y - visual_h) * 0.5), Vector2(visual_w, visual_h))

func _draw_layout_toggle(hit: Rect2, target_mode: String, accent: Color, on_title := false) -> void:
	var r := layout_toggle_visual_rect(hit, on_title)
	draw_rect(r, Color(0.003, 0.009, 0.024, 0.28), true)
	draw_rect(r, Color(accent.r, accent.g, accent.b, 0.28), false, 1.0)
	draw_string(_fontB, Vector2(r.position.x + 6.0, r.position.y + r.size.y * 0.70), "D", HORIZONTAL_ALIGNMENT_LEFT, 14.0, 11, Color(0.92, 0.96, 1.0, 0.58))
	var arrow_x := r.position.x + 23.0
	var cy := r.position.y + r.size.y * 0.50
	draw_line(Vector2(arrow_x - 2.0, cy - 2.0), Vector2(arrow_x, cy), Color(accent.r, accent.g, accent.b, 0.36), 1.0)
	draw_line(Vector2(arrow_x, cy), Vector2(arrow_x - 2.0, cy + 2.0), Color(accent.r, accent.g, accent.b, 0.36), 1.0)
	var icon_h := 13.0 if target_mode == "portrait" else 8.0
	var icon_w := 9.0 if target_mode == "portrait" else 14.0
	var icon := Rect2(Vector2(r.end.x - icon_w - 7.0, cy - icon_h * 0.5), Vector2(icon_w, icon_h))
	draw_rect(icon, Color(accent.r, accent.g, accent.b, 0.04), true)
	draw_rect(icon, Color(accent.r, accent.g, accent.b, 0.48), false, 1.0)

func chapter_map_panel_rect(sz: Vector2) -> Rect2:
	var compact := sz.x < 620.0
	var margin := 10.0 if compact else 20.0
	var safe_top := _safe_top(sz)
	var safe_bottom := _safe_bottom(sz)
	var available_h := maxf(420.0, safe_bottom - safe_top - margin)
	var w := minf(1180.0, sz.x - margin * 2.0)
	var h := available_h if compact else minf(680.0, available_h)
	return Rect2(Vector2((sz.x - w) * 0.5, safe_top + (available_h - h) * 0.5), Vector2(w, h))

func _chapter_map_header_h(sz: Vector2) -> float:
	return 76.0 if sz.x < 620.0 else 88.0

func _chapter_map_footer_h(sz: Vector2) -> float:
	return 82.0 if sz.x < 620.0 else 84.0

func _chapter_map_content_rect(sz: Vector2) -> Rect2:
	var panel := chapter_map_panel_rect(sz)
	var pad := 12.0 if sz.x < 620.0 else 16.0
	var header := _chapter_map_header_h(sz)
	var footer := _chapter_map_footer_h(sz)
	return Rect2(
		panel.position + Vector2(pad, header),
		Vector2(panel.size.x - pad * 2.0, panel.size.y - header - footer - pad)
	)

func _chapter_map_columns(sz: Vector2, count: int) -> int:
	if sz.x < 620.0:
		return mini(2, maxi(1, count))
	if sz.x < 980.0:
		return mini(4, maxi(1, count))
	return mini(5, maxi(1, count))

## Rect public utilisé aussi par le routeur d'input de main3d.gd.
func chapter_map_card_rect(chapter: int, sz: Vector2) -> Rect2:
	var count := chapter_map_chapters.size()
	if chapter < 1 or chapter > count:
		return Rect2()
	var content := _chapter_map_content_rect(sz)
	var cols := _chapter_map_columns(sz, count)
	var rows := ceili(float(count) / float(cols))
	var gap := 6.0 if sz.x < 620.0 else 10.0
	var card_w := (content.size.x - gap * float(cols - 1)) / float(cols)
	var card_h := (content.size.y - gap * float(rows - 1)) / float(rows)
	var row := int(floor(float(chapter - 1) / float(cols)))
	var logical_col := (chapter - 1) % cols
	# Chemin en serpent : le regard suit naturellement CH1 → CH13.
	var col := logical_col if row % 2 == 0 else cols - 1 - logical_col
	return Rect2(
		content.position + Vector2(float(col) * (card_w + gap), float(row) * (card_h + gap)),
		Vector2(card_w, card_h)
	)

func chapter_map_close_rect(sz: Vector2) -> Rect2:
	var panel := chapter_map_panel_rect(sz)
	var compact := sz.x < 620.0
	var gap := 8.0 if compact else 12.0
	var h := 44.0 if compact else 48.0
	var total_w := panel.size.x - (20.0 if compact else 28.0)
	var y := panel.end.y - h - (8.0 if compact else 10.0)
	if chapter_map_chapters.is_empty():
		var empty_w := minf(280.0, total_w)
		return Rect2(Vector2(panel.position.x + (panel.size.x - empty_w) * 0.5, y), Vector2(empty_w, h))
	var close_w := (total_w - gap) * 0.34
	return Rect2(Vector2(panel.position.x + (panel.size.x - total_w) * 0.5, y), Vector2(close_w, h))

func chapter_map_play_rect(sz: Vector2) -> Rect2:
	if chapter_map_chapters.is_empty():
		return Rect2()
	var panel := chapter_map_panel_rect(sz)
	var compact := sz.x < 620.0
	var gap := 8.0 if compact else 12.0
	var h := 44.0 if compact else 48.0
	var total_w := panel.size.x - (20.0 if compact else 28.0)
	var close_w := (total_w - gap) * 0.34
	var y := panel.end.y - h - (8.0 if compact else 10.0)
	return Rect2(
		Vector2(panel.position.x + (panel.size.x - total_w) * 0.5 + close_w + gap, y),
		Vector2(total_w - close_w - gap, h)
	)

func _chapter_data(chapter: int) -> Dictionary:
	for raw in chapter_map_chapters:
		if raw is Dictionary and int((raw as Dictionary).get("chapter", 0)) == chapter:
			return raw as Dictionary
	return {}

func _chapter_mode_label(mode: String) -> String:
	return String({
		"official": "EPISODE 1",
		"generated": "EPISODE 1",
		"infinite": "INFINI",
		"personal": "ATELIER",
		"daily": "DEFI",
	}.get(mode, "EPISODE 1"))

func _medal_rank_color(rank: int) -> Color:
	match clampi(rank, 0, 3):
		1:
			return Color(0.78, 0.42, 0.20)
		2:
			return Color(0.76, 0.84, 0.96)
		3:
			return Color(1.0, 0.76, 0.18)
	return Color(0.20, 0.25, 0.38)

func _draw_chapter_lock(r: Rect2, col: Color) -> void:
	var c := Vector2(r.end.x - 20.0, r.position.y + 20.0)
	draw_arc(c, 7.0, PI, TAU, 14, col, 1.5)
	draw_rect(Rect2(c + Vector2(-8.0, -1.0), Vector2(16.0, 12.0)), col, false, 1.5)

func _draw_chapter_card(data: Dictionary, r: Rect2) -> void:
	var unlocked := bool(data.get("unlocked", false))
	var completed := bool(data.get("completed", false))
	var current := bool(data.get("current", false))
	var selected := int(data.get("chapter", 0)) == chapter_map_selected
	var accent := Color(0.22, 0.96, 1.0)
	if completed:
		accent = Color(0.36, 1.0, 0.58)
	elif current:
		accent = Color(1.0, 0.42, 0.82)
	elif not unlocked:
		accent = Color(0.36, 0.40, 0.52)
	draw_rect(r.grow(4.0), Color(accent.r, accent.g, accent.b, 0.10 if selected else 0.035), true)
	draw_rect(r, Color(0.005, 0.010, 0.025, 0.95 if unlocked else 0.88), true)
	draw_rect(r, Color(accent.r, accent.g, accent.b, 1.0 if selected else (0.72 if unlocked else 0.34)), false, 2.5 if selected else 1.5)
	if selected:
		draw_line(r.position + Vector2(7.0, 6.0), Vector2(r.end.x - 7.0, r.position.y + 6.0), Color(1, 1, 1, 0.56), 1.0)

	var compact_card := r.size.y < 100.0
	var title_h := int(clampf(r.size.y * 0.19, 13.0, 22.0))
	var sub_h := int(clampf(r.size.y * 0.12, 10.0, 15.0))
	var chapter := int(data.get("chapter", 0))
	var first_stage := int(data.get("first_stage", 1))
	var last_stage := int(data.get("last_stage", first_stage))
	draw_string(_fontB, r.position + Vector2(9.0, 8.0 + float(title_h)), "CH %02d" % chapter, HORIZONTAL_ALIGNMENT_LEFT, r.size.x - 18.0, title_h, Color(0.94, 0.98, 1.0, 0.94 if unlocked else 0.54))
	var range_text := "S%d–%d" % [first_stage, last_stage]
	draw_string(_font, r.position + Vector2(9.0, 12.0 + float(title_h + sub_h)), range_text, HORIZONTAL_ALIGNMENT_LEFT, r.size.x - 18.0, sub_h, Color(accent.r, accent.g, accent.b, 0.84 if unlocked else 0.46))
	if not unlocked:
		_draw_chapter_lock(r, Color(accent.r, accent.g, accent.b, 0.58))

	var stages: Array = data.get("stages", [])
	if unlocked and not stages.is_empty():
		var inner_w := r.size.x - 14.0
		var step := inner_w / float(stages.size())
		var pip_y := r.position.y + r.size.y * (0.69 if compact_card else 0.67)
		var radius := clampf(minf(r.size.x, r.size.y) * 0.025, 1.8, 3.2)
		for i in range(stages.size()):
			var stage_data: Dictionary = stages[i]
			var cx := r.position.x + 7.0 + step * (float(i) + 0.5)
			var medals := PerformanceMedals.unpack(int(stage_data.get("code", 0)))
			var ranks := [int(medals["time"]), int(medals["precision"]), int(medals["rebounds"])]
			for axis in range(3):
				var pip_col := _medal_rank_color(ranks[axis])
				var pip_x := cx + (float(axis) - 1.0) * radius * 2.7
				draw_circle(Vector2(pip_x, pip_y), radius, Color(pip_col.r, pip_col.g, pip_col.b, 0.95 if ranks[axis] > 0 else 0.40))
				draw_arc(Vector2(pip_x, pip_y), radius, 0.0, TAU, 10, Color(1, 1, 1, 0.22), 0.7)
			if not compact_card:
				draw_string(_font, Vector2(cx - step * 0.5, pip_y - radius * 2.5), str(int(stage_data.get("stage", 0))), HORIZONTAL_ALIGNMENT_CENTER, step, sub_h, Color(0.72, 0.82, 0.94, 0.68))

	var points := int(data.get("points", 0))
	var max_points := maxi(1, int(data.get("max_points", 1)))
	var bar := Rect2(Vector2(r.position.x + 8.0, r.end.y - 9.0), Vector2(r.size.x - 16.0, 3.0))
	draw_rect(bar, Color(0.20, 0.26, 0.42, 0.58), true)
	if points > 0:
		draw_rect(Rect2(bar.position, Vector2(bar.size.x * clampf(float(points) / float(max_points), 0.0, 1.0), bar.size.y)), accent, true)
	draw_string(_fontB, Vector2(r.position.x, r.end.y - 14.0), "%d/%d" % [points, max_points], HORIZONTAL_ALIGNMENT_CENTER, r.size.x, sub_h, Color(0.84, 0.90, 1.0, 0.76 if unlocked else 0.34))

func _draw_chapter_map(sz: Vector2) -> void:
	draw_rect(Rect2(Vector2.ZERO, sz), Color(0.0, 0.0, 0.012, 0.88), true)
	var panel := chapter_map_panel_rect(sz)
	var cyan := Color(0.16, 0.94, 1.0)
	var magenta := Color(1.0, 0.28, 0.78)
	draw_rect(panel.grow(7.0), Color(cyan.r, cyan.g, cyan.b, 0.055), true)
	draw_rect(panel, Color(0.003, 0.007, 0.022, 0.975), true)
	draw_rect(panel, Color(cyan.r, cyan.g, cyan.b, 0.76), false, 2.0)
	draw_line(panel.position + Vector2(14.0, _chapter_map_header_h(sz) - 8.0), Vector2(panel.end.x - 14.0, panel.position.y + _chapter_map_header_h(sz) - 8.0), Color(magenta.r, magenta.g, magenta.b, 0.42), 1.0)

	var title_h := 25 if sz.x < 620.0 else 32
	var sub_h := 12 if sz.x < 620.0 else 15
	draw_string(_fontB, Vector2(panel.position.x, panel.position.y + 31.0 if sz.x < 620.0 else panel.position.y + 37.0), "CARTE · %s" % _chapter_mode_label(chapter_map_mode), HORIZONTAL_ALIGNMENT_CENTER, panel.size.x, title_h, Color(0.96, 1.0, 1.0))
	var total_points := 0
	for raw in chapter_map_chapters:
		if raw is Dictionary:
			total_points += int((raw as Dictionary).get("points", 0))
	var header_sub := "%d CHAPITRES  ·  %d STAGES  ·  %d MED" % [chapter_map_chapters.size(), chapter_map_total_stages, total_points]
	draw_string(_font, Vector2(panel.position.x, panel.position.y + 55.0 if sz.x < 620.0 else panel.position.y + 65.0), header_sub, HORIZONTAL_ALIGNMENT_CENTER, panel.size.x, sub_h, Color(0.72, 0.86, 1.0, 0.82))

	if chapter_map_chapters.is_empty():
		var empty_text := "CARTE SANS FIN" if chapter_map_mode == "infinite" else "AUCUN STAGE DANS CE MODE"
		draw_string(_fontB, Vector2(panel.position.x, panel.position.y + panel.size.y * 0.48), empty_text, HORIZONTAL_ALIGNMENT_CENTER, panel.size.x, int(clampf(panel.size.x * 0.038, 18.0, 32.0)), Color(0.82, 0.90, 1.0, 0.84))
		_draw_action_button(chapter_map_close_rect(sz), "FERMER", Color(0.72, 0.78, 1.0))
		return

	# Liaison néon avant les cartes : le chemin reste visible sans gêner les textes.
	for chapter in range(1, chapter_map_chapters.size()):
		var a := chapter_map_card_rect(chapter, sz).get_center()
		var b := chapter_map_card_rect(chapter + 1, sz).get_center()
		var path_col := cyan.lerp(magenta, float(chapter - 1) / float(maxi(1, chapter_map_chapters.size() - 1)))
		draw_line(a, b, Color(path_col.r, path_col.g, path_col.b, 0.22), 3.0)
		draw_line(a, b, Color(path_col.r, path_col.g, path_col.b, 0.42), 1.0)

	for raw in chapter_map_chapters:
		if raw is Dictionary:
			var data := raw as Dictionary
			_draw_chapter_card(data, chapter_map_card_rect(int(data.get("chapter", 0)), sz))

	var selected := _chapter_data(chapter_map_selected)
	if selected.is_empty():
		selected = chapter_map_chapters[0]
	var detail := "CH %02d  ·  S%d–%d  ·  %d/%d MED" % [
		int(selected.get("chapter", 1)),
		int(selected.get("first_stage", 1)),
		int(selected.get("last_stage", 1)),
		int(selected.get("points", 0)),
		int(selected.get("max_points", 0)),
	]
	var close_r := chapter_map_close_rect(sz)
	draw_string(_font, Vector2(panel.position.x, close_r.position.y - 9.0), detail, HORIZONTAL_ALIGNMENT_CENTER, panel.size.x, sub_h, Color(0.82, 0.90, 1.0, 0.86))
	_draw_action_button(close_r, "FERMER", Color(0.72, 0.78, 1.0))
	var can_play := bool(selected.get("unlocked", false))
	var play_label := "JOUER S%d" % int(selected.get("recommended_stage", 1)) if can_play else "VERROUILLE"
	_draw_action_button(chapter_map_play_rect(sz), play_label, Color(0.30, 1.0, 0.58) if can_play else Color(0.34, 0.38, 0.50))

func _draw_mode_button(r: Rect2, title: String, sub: String, accent: Color, locked := false, selected := false) -> void:
	draw_rect(r.grow(9.0), Color(accent.r, accent.g, accent.b, 0.09 if selected else 0.045), true)
	draw_rect(r, Color(0.008, 0.014, 0.030, 0.94), true)
	draw_rect(r, Color(accent.r, accent.g, accent.b, 1.0 if selected else 0.72), false, 2.0 if not selected else 3.0)
	if selected:
		draw_rect(r.grow(3.0), Color(1.0, 1.0, 1.0, 0.68), false, 2.0)
	draw_line(r.position + Vector2(10.0, 7.0), r.position + Vector2(r.size.x - 10.0, 7.0), Color(1, 1, 1, 0.22), 1.0)
	draw_line(r.position + Vector2(10.0, r.size.y - 8.0), r.position + Vector2(r.size.x - 10.0, r.size.y - 8.0), Color(accent.r, accent.g, accent.b, 0.26), 1.0)
	var title_cap := 44.0 if _native_mobile() else 34.0
	var sub_cap := 28.0 if _native_mobile() else 20.0
	var title_h := int(clampf(r.size.y * (0.40 if _native_mobile() else 0.36), 20.0, title_cap))
	var sub_h := int(clampf(r.size.y * (0.24 if _native_mobile() else 0.21), 12.0, sub_cap))
	var core := Color(0.98, 1.0, 1.0) if not locked else Color(0.86, 0.90, 0.98)
	draw_string(_fontB, Vector2(r.position.x + 16.0, r.position.y + r.size.y * 0.42), title, HORIZONTAL_ALIGNMENT_LEFT, r.size.x - 72.0, title_h, core)
	draw_string(_font, Vector2(r.position.x + 17.0, r.position.y + r.size.y * 0.72), sub, HORIZONTAL_ALIGNMENT_LEFT, r.size.x - 78.0, sub_h, Color(accent.r, accent.g, accent.b, 0.90))
	if selected and not locked:
		draw_string(_fontB, Vector2(r.position.x + 17.0, r.position.y + r.size.y * 0.91), "PRET", HORIZONTAL_ALIGNMENT_LEFT, r.size.x - 80.0, sub_h, Color(1.0, 1.0, 1.0, 0.74))
	if locked:
		var lock_r := Rect2(r.position + Vector2(r.size.x - 55.0, 13.0), Vector2(28.0, 26.0))
		draw_arc(lock_r.position + Vector2(14.0, 10.0), 8.0, PI, TAU, 18, Color(accent.r, accent.g, accent.b, 0.78), 2.0)
		draw_rect(Rect2(lock_r.position + Vector2(5.0, 10.0), Vector2(18.0, 13.0)), Color(accent.r, accent.g, accent.b, 0.52), false, 2.0)
	else:
		var mark_x := r.position.x + r.size.x - 26.0
		var mark_y := r.position.y + r.size.y * 0.50
		draw_line(Vector2(mark_x - 8.0, mark_y - 7.0), Vector2(mark_x, mark_y), Color(accent.r, accent.g, accent.b, 0.90), 2.0)
		draw_line(Vector2(mark_x, mark_y), Vector2(mark_x - 8.0, mark_y + 7.0), Color(accent.r, accent.g, accent.b, 0.90), 2.0)

func _draw_daily_button(sz: Vector2) -> void:
	var r := title_daily_button_rect(sz)
	var accent := Color(1.0, 0.78, 0.20)
	var selected := title_selection == "daily"
	draw_rect(r.grow(6.0), Color(accent.r, accent.g, accent.b, 0.10 if selected else 0.045), true)
	draw_rect(r, Color(0.010, 0.012, 0.026, 0.95), true)
	draw_rect(r, Color(accent.r, accent.g, accent.b, 1.0 if selected else 0.76), false, 3.0 if selected else 1.5)
	if selected:
		draw_rect(r.grow(2.0), Color(1.0, 1.0, 1.0, 0.62), false, 1.5)
	var date_label := "UTC"
	var date_parts := daily_id.split("-", false)
	if date_parts.size() == 3:
		date_label = "%s.%s UTC" % [String(date_parts[2]), String(date_parts[1])]
	var title := "DEFI DU JOUR · %s" % date_label
	if daily_cleared:
		title += " · TERMINE"
	var status := "5 STAGES · NORMAL"
	if daily_attempts > 0:
		status = "BEST %d · S%d/5 · %d ESSAI%s" % [daily_best_score, maxi(1, daily_best_stage), daily_attempts, "S" if daily_attempts > 1 else ""]
	if daily_streak > 0:
		status += " · SERIE %d" % daily_streak
	if daily_online_status != "":
		status += " · %s" % daily_online_status
	var title_h := int(clampf(r.size.y * 0.36, 14.0, 19.0))
	var sub_h := int(clampf(r.size.y * 0.24, 10.0, 13.0))
	draw_string(_fontB, r.position + Vector2(13.0, r.size.y * 0.43), title, HORIZONTAL_ALIGNMENT_LEFT, r.size.x - 42.0, title_h, Color(1.0, 0.98, 0.90))
	draw_string(_font, r.position + Vector2(13.0, r.size.y * 0.79), status, HORIZONTAL_ALIGNMENT_LEFT, r.size.x - 42.0, sub_h, Color(accent.r, accent.g, accent.b, 0.92))
	var mark_x := r.end.x - 16.0
	var mark_y := r.position.y + r.size.y * 0.50
	draw_line(Vector2(mark_x - 7.0, mark_y - 6.0), Vector2(mark_x, mark_y), Color(accent.r, accent.g, accent.b, 0.92), 2.0)
	draw_line(Vector2(mark_x, mark_y), Vector2(mark_x - 7.0, mark_y + 6.0), Color(accent.r, accent.g, accent.b, 0.92), 2.0)


func _cosmetic_equipped(kind: String, index: int) -> bool:
	return index == (cosmetic_ball_skin if kind == Cosmetics.KIND_BALL else cosmetic_paddle_skin)


func _cosmetic_owned(kind: String, index: int) -> bool:
	var owned_items := cosmetic_owned_ball if kind == Cosmetics.KIND_BALL else cosmetic_owned_paddle
	return owned_items.has(index)


func cosmetics_goal_text() -> String:
	var goal := Cosmetics.next_goal({
		"shards": profile_shards,
		"ownedBall": cosmetic_owned_ball,
		"ownedPaddle": cosmetic_owned_paddle,
	})
	if goal.is_empty():
		return "COLLECTION COMPLETE · ECLATS GAGNES EN JOUANT"
	var name := String(goal.get("name", "STYLE")).to_upper()
	var price := int(goal.get("price", 0))
	if bool(goal.get("affordable", false)):
		return "%s DISPONIBLE · %d ECLATS · GAGNES EN JOUANT" % [name, price]
	return "PROCHAIN %s · %d/%d · GAGNES EN JOUANT" % [name, profile_shards, price]


func _draw_cosmetic_card(kind: String, index: int, r: Rect2) -> void:
	var data := Cosmetics.skin(kind, index)
	if data.is_empty() or r.size.x <= 0.0 or r.size.y <= 0.0:
		return
	var accent := Cosmetics.color(kind, index)
	var equipped := _cosmetic_equipped(kind, index)
	var owned := _cosmetic_owned(kind, index)
	var price := int(data.get("price", 0))
	var affordable := owned or profile_shards >= price
	draw_rect(r.grow(3.0), Color(accent.r, accent.g, accent.b, 0.08 if equipped else 0.035), true)
	draw_rect(r, Color(0.006, 0.012, 0.028, 0.96), true)
	draw_rect(r, Color(accent.r, accent.g, accent.b, 0.96 if equipped else (0.68 if affordable else 0.30)), false, 2.5 if equipped else 1.4)
	if equipped:
		draw_rect(r.grow(2.0), Color(1.0, 1.0, 1.0, 0.72), false, 1.5)
	var title_h := int(clampf(r.size.x * 0.16, 9.0, 13.0))
	var status_h := int(clampf(r.size.x * 0.14, 8.0, 11.0))
	draw_string(_fontB, Vector2(r.position.x, r.position.y + 15.0), String(data.get("name", "?")).to_upper(), HORIZONTAL_ALIGNMENT_CENTER, r.size.x, title_h, Color(0.94, 0.98, 1.0, 0.94 if affordable else 0.56))
	var visual_center := Vector2(r.get_center().x, r.position.y + r.size.y * 0.53)
	if kind == Cosmetics.KIND_BALL:
		var radius := clampf(minf(r.size.x, r.size.y) * 0.15, 7.0, 15.0)
		draw_circle(visual_center, radius + 4.0, Color(accent.r, accent.g, accent.b, 0.10))
		draw_circle(visual_center, radius, Color(accent.r, accent.g, accent.b, 0.88 if affordable else 0.40))
		draw_circle(visual_center - Vector2(radius * 0.28, radius * 0.30), maxf(2.0, radius * 0.24), Color(1.0, 1.0, 1.0, 0.78 if affordable else 0.34))
	else:
		var sample := Rect2(visual_center - Vector2(minf(21.0, r.size.x * 0.31), 10.0), Vector2(minf(42.0, r.size.x * 0.62), 20.0))
		draw_rect(sample.grow(3.0), Color(accent.r, accent.g, accent.b, 0.10), true)
		draw_rect(sample, Color(accent.r, accent.g, accent.b, 0.88 if affordable else 0.40), false, 4.0)
	var status := "EQUIPE" if equipped else ("ACQUIS" if owned else "%d E" % price)
	draw_string(_fontB if equipped else _font, Vector2(r.position.x, r.end.y - 7.0), status, HORIZONTAL_ALIGNMENT_CENTER, r.size.x, status_h, Color(1.0, 1.0, 1.0, 0.92 if affordable else 0.48))


func _draw_cosmetics(sz: Vector2) -> void:
	var panel := cosmetics_panel_rect(sz)
	draw_rect(panel.grow(6.0), Color(0.18, 0.96, 1.0, 0.06), true)
	draw_rect(panel, Color(0.0, 0.0, 0.012, 0.96), true)
	draw_rect(panel, Color(0.30, 0.92, 1.0, 0.90), false, 2.0)
	var title_h := 19 if _phone_landscape(sz) else 24
	var sub_h := 10 if _phone_landscape(sz) else 12
	draw_string(_fontB, Vector2(panel.position.x, panel.position.y + 27.0), "STYLE · %d ECLATS" % profile_shards, HORIZONTAL_ALIGNMENT_CENTER, panel.size.x, title_h, Color(0.96, 1.0, 1.0))
	var instruction := cosmetics_status if cosmetics_status != "" else cosmetics_goal_text()
	draw_string(_font, Vector2(panel.position.x + 8.0, panel.position.y + (48.0 if _phone_landscape(sz) else 53.0)), instruction, HORIZONTAL_ALIGNMENT_CENTER, panel.size.x - 16.0, sub_h, Color(1.0, 0.80, 0.32) if cosmetics_status != "" else Color(0.70, 0.86, 1.0, 0.82))
	for kind in Cosmetics.KINDS:
		var row := cosmetics_row_rect(kind, sz)
		var row_label := "BILLE" if kind == Cosmetics.KIND_BALL else "RAQUETTE"
		draw_string(_fontB, Vector2(row.position.x, row.position.y + 13.0), row_label, HORIZONTAL_ALIGNMENT_LEFT, row.size.x, 12, Color(0.72, 0.90, 1.0, 0.86))
		for index in range(Cosmetics.catalog(kind).size()):
			_draw_cosmetic_card(kind, index, cosmetic_card_rect(kind, index, sz))
	_draw_action_button(cosmetics_back_rect(sz), "RETOUR", Color(1.0, 0.42, 0.62))


func _draw_data_options(sz: Vector2) -> void:
	var panel := data_options_panel_rect(sz)
	draw_rect(panel.grow(5.0), Color(0.0, 0.0, 0.0, 0.32), true)
	draw_rect(panel, Color(0.0, 0.0, 0.0, 0.94), true)
	draw_rect(panel, Color(0.30, 0.92, 1.0, 0.88), false, 2.0)
	_ctext(sz, "DONNEES LOCALES", panel.position.y + 12.0, 18 if _phone_landscape(sz) else 21, Color(0.45, 0.96, 1.0))
	_ctext(sz, "DESACTIVEES PAR DEFAUT · AUCUN ENVOI", panel.position.y + 37.0, 11 if _phone_landscape(sz) else 13, Color(0.78, 0.86, 0.92))
	var count_y := panel.position.y + (50.0 if _phone_landscape(sz) else 56.0)
	_ctext(sz, "%d / 256 RESUMES" % local_telemetry_count, count_y, 11 if _phone_landscape(sz) else 13, Color(1.0, 0.82, 0.30))
	var toggle := data_toggle_rect(sz)
	var toggle_label := "MESURES OUI" if local_telemetry_enabled else "MESURES NON"
	var toggle_color := Color(0.30, 1.0, 0.72) if local_telemetry_enabled else Color(0.72, 0.74, 0.84)
	_draw_action_button(toggle, toggle_label, toggle_color)
	if local_telemetry_enabled:
		draw_rect(toggle.grow(2.0), Color(1.0, 1.0, 1.0, 0.78), false, 2.0)
	var copy_label := "COPIE OK" if local_telemetry_status == "copied" else "COPIER JSON"
	var clear_label := "CONFIRMER" if local_telemetry_status == "confirm_clear" else ("EFFACE" if local_telemetry_status == "cleared" else "EFFACER")
	_draw_action_button(data_copy_rect(sz), copy_label, Color(0.72, 0.78, 1.0))
	_draw_action_button(data_clear_rect(sz), clear_label, Color(1.0, 0.52, 0.28))
	_draw_action_button(data_back_rect(sz), "RETOUR", Color(1.0, 0.42, 0.62))

func _draw_title_mode_buttons(sz: Vector2) -> void:
	_draw_daily_button(sz)
	var episode_one := title_mode_button_rect("episode1", sz)
	var episode_two := title_mode_button_rect("episode2", sz)
	var episode_three := title_mode_button_rect("episode3", sz)
	var infinite := title_mode_button_rect("infinite", sz)
	var episode_one_sub := "50 STAGES" if full_game_unlocked else "%d / 50 DEMO" % mini(free_stage_count, maxi(0, generated_count))
	var episode_two_sub := "50 STAGES" if episode_two_available else "50 STAGES · BIENTOT"
	var episode_three_sub := "50 STAGES" if episode_three_available else "50 STAGES · BIENTOT"
	_draw_mode_button(episode_one, "EPISODE 1", episode_one_sub, Color(0.30, 0.95, 1.0), false, title_selection == "episode1")
	_draw_mode_button(episode_two, "EPISODE 2", episode_two_sub, Color(0.52, 1.0, 0.35), not episode_two_available, title_selection == "episode2")
	_draw_mode_button(episode_three, "EPISODE 3", episode_three_sub, Color(1.0, 0.64, 0.22), not episode_three_available, title_selection == "episode3")
	_draw_mode_button(infinite, "INFINI", "PROCEDURAL", Color(0.92, 0.50, 1.0), not full_game_unlocked, title_selection == "infinite")
	var play_label := "LANCER"
	if title_selection in ["episode2", "episode3"]:
		play_label = "BIENTOT"
	elif title_selection == "infinite" and not full_game_unlocked:
		play_label = "DEBLOQUER"
	elif title_selection == "daily":
		play_label = "DEFI DU JOUR"
	if not options_open:
		if resume_available:
			var resume_label := ("REPRISE S%d" if _title_compact(sz) or _phone_landscape(sz) else "REPRENDRE S%d") % resume_stage
			_draw_action_button(title_play_button_rect(sz), resume_label, Color(0.20, 1.0, 0.62))
			_draw_action_button(title_new_button_rect(sz), "NOUVELLE" if play_label == "LANCER" else play_label, Color(0.98, 0.18, 0.74))
		else:
			_draw_action_button(title_play_button_rect(sz), play_label, Color(0.98, 0.18, 0.74))
	if options_open:
		if cosmetics_open:
			_draw_cosmetics(sz)
			return
		if data_options_open:
			_draw_data_options(sz)
			return
		var panel := options_panel_rect(sz)
		draw_rect(panel.grow(5.0), Color(0.0, 0.0, 0.0, 0.32), true)
		draw_rect(panel, Color(0.0, 0.0, 0.0, 0.92), true)
		draw_rect(panel, Color(0.70, 0.74, 1.0, 0.88), false, 2.0)
		var quality_labels := {"weak": "FLUIDE", "strong": "QUALITE"} if (_native_mobile() or touch_mode) else {"weak": "PC FAIBLE", "strong": "PC COSTAUD"}
		for q in ["weak", "strong"]:
			var qr := quality_choice_rect(q, sz)
			var qidx: int = int({"weak": 0, "strong": 1}[q])
			_draw_action_button(qr, quality_labels[q], Color(0.20, 0.95, 1.0))
			if render_quality == qidx:
				draw_rect(qr.grow(2.0), Color(1.0, 1.0, 1.0, 0.72), false, 2.0)
		for control in ["simple", "classic"]:
			var cr := controls_choice_rect(control, sz)
			_draw_action_button(cr, "1 DOIGT" if control == "simple" else "CLASSIQUE", Color(0.52, 1.0, 0.35))
			if touch_controls == control:
				draw_rect(cr.grow(2.0), Color(1.0, 1.0, 1.0, 0.72), false, 2.0)
		for fx in ["comfort", "neon"]:
			var fr := effects_choice_rect(fx, sz)
			_draw_action_button(fr, "FX CONFORT" if fx == "comfort" else "FX NEON", Color(1.0, 0.56, 0.84))
			if reduced_fx == (fx == "comfort"):
				draw_rect(fr.grow(2.0), Color(1.0, 1.0, 1.0, 0.72), false, 2.0)
		var accessibility_labels := {
			"color_standard": "COULEURS",
			"color_assist": "DALTONIEN",
			"hud_normal": "HUD 100%",
			"hud_large": "HUD 124%",
		}
		for a11y in ["color_standard", "color_assist", "hud_normal", "hud_large"]:
			var ar := accessibility_choice_rect(a11y, sz)
			var a11y_col := Color(1.0, 0.62, 0.12) if a11y == "color_assist" else Color(0.30, 0.88, 1.0)
			_draw_action_button(ar, accessibility_labels[a11y], a11y_col)
			var selected := (color_mode == "assist") if a11y.begins_with("color_") else (hud_size == ("large" if a11y == "hud_large" else "normal"))
			if selected:
				draw_rect(ar.grow(2.0), Color(1.0, 1.0, 1.0, 0.82), false, 2.0)
		for feedback in ["sound_toggle", "haptics_toggle"]:
			var feedback_rect := feedback_choice_rect(feedback, sz)
			var enabled := sound_enabled if feedback == "sound_toggle" else haptics_enabled
			var feedback_label := ("SON OUI" if enabled else "SON NON") if feedback == "sound_toggle" else ("VIBRE OUI" if enabled else "VIBRE NON")
			var feedback_color := Color(0.30, 1.0, 0.72) if enabled else Color(0.72, 0.74, 0.84)
			_draw_action_button(feedback_rect, feedback_label, feedback_color)
			if enabled:
				draw_rect(feedback_rect.grow(2.0), Color(1.0, 1.0, 1.0, 0.78), false, 2.0)
		var labels := {"easy": "COOL", "normal": "NORMAL", "hard": "DUR"}
		for k in ["easy", "normal", "hard"]:
			var rr := option_choice_rect(k, sz)
			var idx: int = int({"easy": 0, "normal": 1, "hard": 2}[k])
			_draw_action_button(rr, labels[k], Color(0.72, 0.78, 1.0))
			if difficulty == idx:
				draw_rect(rr.grow(2.0), Color(1.0, 1.0, 1.0, 0.72), false, 2.0)
		_draw_action_button(restore_button_rect(sz), "RESTO" if admin_available else "RESTORE", Color(0.72, 1.0, 0.86))
		_draw_action_button(cosmetics_options_button_rect(sz), "STYLE", Color(1.0, 0.72, 0.28))
		_draw_action_button(data_options_button_rect(sz), "DATA" if admin_available else "DONNEES", Color(0.30, 0.92, 1.0))
		if admin_available:
			var admin_rect := admin_options_button_rect(sz)
			_draw_action_button(admin_rect, "ADMIN", Color(0.30, 1.0, 0.62) if admin_active else Color(0.30, 0.92, 1.0))
			if admin_active:
				draw_rect(admin_rect.grow(2.0), Color(1.0, 1.0, 1.0, 0.82), false, 2.0)
		_draw_action_button(options_close_button_rect(sz), "SORTIR", Color(1.0, 0.42, 0.62))

func _draw_hud_buttons(sz: Vector2) -> void:
	if editor_active:
		return
	if options_open and String(game.status) in ["title", "intro"]:
		return
	if tutorial_mode and (tutorial_complete or tutorial_failed):
		return
	var editor_label := ("ATELIER" if String(game.status) in ["title", "intro"] else "EDITEUR") if editor_unlocked else "ATELIER +"
	if String(game.status) in ["title", "intro"]:
		_draw_action_button(title_tutorial_button_rect(sz), "TUTO", Color(0.98, 0.92, 0.35))
		_draw_action_button(title_map_button_rect(sz), "RANK" if campaign_mode == "daily" else "CARTE", Color(0.34, 1.0, 0.62))
		_draw_action_button(title_editor_button_rect(sz), editor_label, Color(0.20, 0.85, 1.0))
		_draw_action_button(title_options_button_rect(sz), "OPTIONS", Color(0.70, 0.74, 1.0))
		if layout_toggle_visible:
			var target := "portrait" if game_layout_mode == "wide" else "wide"
			var accent := Color(1.0, 0.48, 0.92) if target == "portrait" else Color(0.15, 0.96, 1.0)
			_draw_layout_toggle(title_layout_button_rect(sz), target, accent, true)
	else:
		_draw_action_button(editor_button_rect(sz), editor_label, Color(0.20, 0.85, 1.0))
	if String(game.status) in ["ready", "playing", "paused"]:
		_draw_action_button(quit_button_rect(sz), "QUIT", _danger())
	if touch_mode and String(game.status) in ["playing", "paused"]:
		_draw_action_button(pause_button_rect(sz), "REPRENDRE" if String(game.status) == "paused" else "PAUSE", Color(0.38, 0.80, 1.0))
		if String(game.status) == "playing" and touch_controls == "simple":
			var boost_col := Color(1.0, 0.92, 0.28) if touch_boost_active else Color(1.0, 0.22, 0.74)
			_draw_action_button(boost_button_rect(sz), "BOOST", boost_col)

func _draw_lives(sz: Vector2, mx: float, topY: float, hs: int) -> void:
	if game == null:
		return
	var total := maxi(0, int(game.lives))
	if total <= 0:
		return
	var max_cols := 10 if sz.x >= 720.0 else 7
	var rows := ceili(float(total) / float(max_cols))
	rows = clampi(rows, 1, 4)
	var cols := ceili(float(total) / float(rows))
	var area_w := sz.x * (0.38 if sz.x >= 720.0 else 0.47)
	var area_h := sz.y * (0.105 if sz.y >= 700.0 else 0.125)
	var lr := minf(sz.y * 0.0145, minf(area_w / (float(cols) * 2.65 + 0.4), area_h / (float(rows) * 2.55 + 0.4)))
	lr = maxf(4.0, lr) * (1.12 if hud_size == "large" else 1.0)
	var gap := lr * 2.55
	var start_y := topY + float(hs) + sz.y * 0.022 + lr
	for i in range(total):
		var row := int(float(i) / float(cols))
		var col := i - row * cols
		_orb(Vector2(mx + lr + float(col) * gap, start_y + float(row) * gap), lr, Color(0.80, 0.82, 0.90))

func game_layout_button_rect(sz: Vector2) -> Rect2:
	var safe := DisplayServer.get_display_safe_area()
	var top_y: float = maxf(float(safe.position.y), sz.y * 0.012) + sz.y * 0.006
	var hs := int(sz.y * 0.036 * _hud_k())
	var h := clampf(sz.y * 0.045, 34.0, 46.0)
	var w := clampf(sz.x * 0.19, 132.0, 210.0)
	var y := maxf(_safe_top(sz), top_y + float(hs) * 0.08)
	return Rect2(Vector2((sz.x - w) * 0.5, y), Vector2(w, h))

func _draw_orientation_chip(sz: Vector2, _topY: float, _hs: int) -> Rect2:
	if game == null or not (String(game.status) in ["ready", "playing", "paused"]):
		return Rect2()
	if not layout_toggle_visible:
		return Rect2()
	var mode := String(game_layout_mode)
	var pref := String(orientation_pref)
	var meaningful := pref == "portrait" or pref == "wide"
	var target := "wide" if mode == "portrait" else "portrait"
	var accent := Color(0.15, 0.96, 1.0) if mode == "wide" else Color(1.0, 0.48, 0.92)
	if meaningful:
		accent = Color(1.0, 0.84, 0.28) if pref != mode else (Color(0.18, 1.0, 0.56) if pref == "wide" else Color(1.0, 0.36, 0.88))
	var r := game_layout_button_rect(sz)
	_draw_layout_toggle(r, target, accent, false)
	return r

func _draw_paywall(sz: Vector2) -> void:
	draw_rect(Rect2(Vector2.ZERO, sz), Color(0.0, 0.0, 0.015, 0.72), true)
	var r := paywall_panel_rect(sz)
	var h := r.size.y
	var compact := h < 410.0
	var accent := Color(0.20, 0.95, 1.0) if paywall_kind == "full_game" else Color(1.0, 0.60, 0.20)
	draw_rect(r.grow(9.0), Color(accent.r, accent.g, accent.b, 0.070), true)
	draw_rect(r, Color(0.015, 0.020, 0.045, 0.96), true)
	draw_rect(r, Color(accent.r, accent.g, accent.b, 0.92), false, 2.0)
	draw_line(r.position + Vector2(14.0, 9.0), r.position + Vector2(r.size.x - 14.0, 9.0), Color(1.0, 0.10, 0.75, 0.38), 2.0)
	var title := "JEU COMPLET" if paywall_kind == "full_game" else "ATELIER PRO"
	_neon(sz, title, r.position.y + (47.0 if compact else 58.0), int(clampf(sz.x * 0.060, 25.0, 46.0)), Color(0.98, 1.0, 1.0), accent)
	var lines: Array[String] = []
	if paywall_kind == "full_game":
		lines = ["EPISODE 1 · 50 STAGES", "INFINI PROCEDURAL", "ACHAT UNIQUE PERMANENT"]
	else:
		lines = ["CREATION DE STAGES", "PACKS PERSO HORS LIGNE", "TEST JOUABLE INTEGRE"]
	var lh := int(clampf(sz.x * 0.030, 14.0, 23.0))
	var line_start := r.position.y + (87.0 if compact else 112.0)
	var line_step := 23.0 if compact else 30.0
	for i in range(lines.size()):
		_ctext(sz, lines[i], line_start + float(i) * line_step, lh, Color(0.88, 0.93, 1.0, 0.92))
	var message_y := paywall_buy_rect(sz).position.y - (15.0 if compact else 18.0)
	if paywall_message != "":
		_ctext(sz, paywall_message, message_y, int(clampf(sz.x * 0.025, 12.0, 19.0)), Color(1.0, 0.85, 0.45, 0.92))
	elif store_message != "":
		_ctext(sz, store_message, message_y, int(clampf(sz.x * 0.025, 12.0, 19.0)), Color(1.0, 0.85, 0.45, 0.92))
	var buy_accent := accent if paywall_buy_enabled else Color(0.38, 0.42, 0.50)
	_draw_action_button(paywall_buy_rect(sz), paywall_buy_label, buy_accent)
	_draw_action_button(paywall_restore_rect(sz), paywall_restore_label, Color(0.72, 1.0, 0.86))
	_draw_action_button(paywall_close_rect(sz), "FERMER", Color(0.86, 0.86, 0.96))

func _draw_finger(c: Vector2, scale: float, col: Color, count := 1) -> void:
	for i in range(count):
		var x := c.x + (float(i) - float(count - 1) * 0.5) * scale * 0.40
		draw_circle(Vector2(x, c.y - scale * 0.18), scale * 0.16, Color(col.r, col.g, col.b, 0.26))
		draw_line(Vector2(x, c.y - scale * 0.04), Vector2(x, c.y + scale * 0.34), Color(col.r, col.g, col.b, 0.92), maxf(2.0, scale * 0.055))

func _draw_tutorial_card(r: Rect2, label: String, line1: String, line2: String, accent: Color, fingers := 1) -> void:
	draw_rect(r.grow(6.0), Color(accent.r, accent.g, accent.b, 0.055), true)
	draw_rect(r, Color(0.006, 0.012, 0.030, 0.94), true)
	draw_rect(r, Color(accent.r, accent.g, accent.b, 0.78), false, 2.0)
	var icon_c := r.position + Vector2(r.size.x * 0.18, r.size.y * 0.50)
	_draw_finger(icon_c, clampf(r.size.y * 0.58, 34.0, 58.0), accent, fingers)
	var title_h := int(clampf(r.size.y * 0.24, 18.0, 26.0))
	var body_h := int(clampf(r.size.y * 0.17, 12.0, 17.0))
	var tx := r.position.x + r.size.x * 0.34
	var tw := r.size.x * 0.60
	draw_string(_fontB, Vector2(tx, r.position.y + r.size.y * 0.36), label, HORIZONTAL_ALIGNMENT_LEFT, tw, title_h, Color(0.98, 1.0, 1.0))
	draw_string(_font, Vector2(tx, r.position.y + r.size.y * 0.61), line1, HORIZONTAL_ALIGNMENT_LEFT, tw, body_h, Color(0.86, 0.93, 1.0, 0.94))
	draw_string(_font, Vector2(tx, r.position.y + r.size.y * 0.80), line2, HORIZONTAL_ALIGNMENT_LEFT, tw, body_h, Color(accent.r, accent.g, accent.b, 0.92))

func _draw_tutorial(sz: Vector2) -> void:
	draw_rect(Rect2(Vector2.ZERO, sz), Color(0.0, 0.0, 0.018, 0.86), true)
	var cyan := Color(0.05, 0.94, 1.0)
	var pink := Color(1.0, 0.16, 0.78)
	var compact := _title_compact(sz)
	var phone_land := _phone_landscape(sz)
	var title_y := _safe_top(sz) + (42.0 if phone_land else clampf(sz.y * (0.070 if compact else 0.080), 44.0, 76.0))
	_neon(sz, "TUTORIEL", title_y, int(clampf(sz.x * (0.054 if phone_land else (0.070 if compact else 0.075)), 26.0, 70.0)), Color(0.98, 1.0, 1.0), cyan)
	var tutorial_subtitle := "3 DÉFIS JOUABLES · 45 SECONDES ENVIRON"
	_ctext(sz, tutorial_subtitle, _safe_top(sz) + (72.0 if phone_land else clampf(sz.y * (0.125 if compact else 0.142), 78.0, 120.0)), int(clampf(sz.x * (0.018 if phone_land else (0.021 if compact else 0.024)), 11.0, 20.0)), Color(1.0, 0.82, 0.96, 0.92))
	var top := _safe_top(sz) + (96.0 if phone_land else clampf(sz.y * (0.165 if compact else 0.190), 112.0, 166.0))
	var bottom_limit := (tutorial_close_button_rect(sz).position.y - 14.0) if compact else tutorial_try_button_rect(sz).position.y - (10.0 if phone_land else 22.0)
	var area_h := maxf(150.0 if (compact or phone_land) else 240.0, bottom_limit - top)
	var labels := [
		[
			"1 · LANCER",
			"tap court" if touch_mode else "clic ou Espace",
			"déclenche la bille",
			Color(1.0, 0.86, 0.25),
			1,
		],
		[
			"2 · VISER",
			"glisse la raquette" if touch_mode else "souris ou flèches",
			"déplace-la sur le côté",
			cyan,
			1,
		],
		[
			"3 · BOOST",
			("bouton ou double tap" if touch_controls == "simple" else "trois doigts ou S") \
				if touch_mode else "S ou clic droit",
			"accélère au bon moment",
			pink,
			1 if touch_controls == "simple" else 3,
		],
	]
	var cards_bottom := top
	if sz.x >= 700.0:
		var gap := 14.0
		var w := minf(380.0, (sz.x - 72.0 - gap * 2.0) / 3.0)
		var x0 := (sz.x - (w * 3.0 + gap * 2.0)) * 0.5
		var h := minf(142.0, area_h)
		for i in range(labels.size()):
			var item: Array = labels[i]
			_draw_tutorial_card(Rect2(Vector2(x0 + float(i) * (w + gap), top), Vector2(w, h)), String(item[0]), String(item[1]), String(item[2]), item[3], int(item[4]))
		cards_bottom = top + h
	else:
		var gap2 := 9.0
		var w2 := minf(420.0, sz.x - 36.0)
		var x2 := (sz.x - w2) * 0.5
		var h2 := minf(112.0, (area_h - gap2 * 2.0) / 3.0)
		for i in range(labels.size()):
			var item: Array = labels[i]
			_draw_tutorial_card(Rect2(Vector2(x2, top + float(i) * (h2 + gap2)), Vector2(w2, h2)), String(item[0]), String(item[1]), String(item[2]), item[3], int(item[4]))
		cards_bottom = top + h2 * 3.0 + gap2 * 2.0
	var summary_y := minf(tutorial_close_button_rect(sz).position.y - 10.0, cards_bottom + 24.0)
	_ctext(sz, onboarding_summary, summary_y, int(clampf(sz.x * 0.020, 11.0, 16.0)), Color(0.72, 0.86, 1.0, 0.78))
	_draw_action_button(tutorial_try_button_rect(sz), "COMMENCER", pink)
	_draw_action_button(tutorial_close_button_rect(sz), "FERMER", Color(0.74, 0.82, 1.0))

func _draw_tutorial_coach(sz: Vector2) -> void:
	var step := clampi(tutorial_step, 0, 2)
	var instructions := [
		[
			"1/3 · LANCE LA BILLE",
			"tap court n'importe où" if touch_mode else "clic ou Espace",
			Color(1.0, 0.86, 0.25),
		],
		[
			"2/3 · GLISSE À CÔTÉ",
			"déplace-la franchement" if touch_mode else "souris ou flèches",
			Color(0.05, 0.94, 1.0),
		],
		[
			"3/3 · BOOST !",
			("bouton ou double tap" if touch_controls == "simple" else "trois doigts ou touche S") \
				if touch_mode else "touche S ou clic droit",
			Color(1.0, 0.16, 0.78),
		],
	]
	var item: Array = instructions[step]
	var accent: Color = item[2]
	var h := 76.0 if _phone_landscape(sz) else 92.0
	var w := minf(660.0, sz.x - 24.0)
	var y := _safe_top(sz) + (44.0 if _phone_landscape(sz) else clampf(sz.y * 0.125, 72.0, 118.0))
	var r := Rect2(Vector2((sz.x - w) * 0.5, y), Vector2(w, h))
	draw_rect(r.grow(6.0), Color(accent.r, accent.g, accent.b, 0.07), true)
	draw_rect(r, Color(0.002, 0.008, 0.022, 0.88), true)
	draw_rect(r, Color(accent.r, accent.g, accent.b, 0.86), false, 2.0)
	var title_h := int(clampf(h * 0.28, 18.0, 26.0))
	var body_h := int(clampf(h * 0.20, 13.0, 18.0))
	draw_string(_fontB, Vector2(r.position.x + 18.0, r.position.y + h * 0.39), String(item[0]), HORIZONTAL_ALIGNMENT_LEFT, r.size.x - 96.0, title_h, Color(0.98, 1.0, 1.0))
	draw_string(_font, Vector2(r.position.x + 18.0, r.position.y + h * 0.72), String(item[1]), HORIZONTAL_ALIGNMENT_LEFT, r.size.x - 96.0, body_h, Color(accent.r, accent.g, accent.b, 0.94))
	draw_string(_fontB, Vector2(r.end.x - 72.0, r.position.y + h * 0.56), "%02ds" % int(tutorial_elapsed_ms / 1000), HORIZONTAL_ALIGNMENT_CENTER, 58.0, body_h, Color(0.78, 0.88, 1.0, 0.82))
	var dot_y := r.end.y - 9.0
	for i in range(3):
		var dot_col := Color(0.18, 1.0, 0.55) if i < step else (accent if i == step else Color(0.36, 0.42, 0.56))
		draw_circle(Vector2(r.position.x + 22.0 + float(i) * 18.0, dot_y), 4.0, dot_col)

func _draw_tutorial_outcome(sz: Vector2) -> void:
	draw_rect(Rect2(Vector2.ZERO, sz), Color(0.0, 0.0, 0.018, 0.86), true)
	var success := tutorial_complete and not tutorial_failed
	var accent := Color(0.18, 1.0, 0.55) if success else _danger()
	var title := "PRÊT !" if success else "ON RÉESSAIE"
	var title_y := _safe_top(sz) + clampf(sz.y * 0.24, 92.0, 210.0)
	_neon(sz, title, title_y, int(clampf(sz.x * 0.105, 40.0, 92.0)), Color(0.98, 1.0, 1.0), accent)
	var message := "3/3 DÉFIS RÉUSSIS" if success else "LE TUNNEL T'A RATTRAPÉ"
	_ctext(sz, message, title_y + clampf(sz.y * 0.11, 50.0, 88.0), int(clampf(sz.x * 0.034, 17.0, 28.0)), Color(accent.r, accent.g, accent.b, 0.96))
	_ctext(sz, "TEMPS %02d S" % int(tutorial_elapsed_ms / 1000), title_y + clampf(sz.y * 0.18, 78.0, 132.0), int(clampf(sz.x * 0.027, 14.0, 22.0)), Color(0.88, 0.94, 1.0, 0.90))
	_ctext(sz, onboarding_summary, title_y + clampf(sz.y * 0.235, 102.0, 172.0), int(clampf(sz.x * 0.019, 11.0, 16.0)), Color(0.72, 0.86, 1.0, 0.78))
	_draw_action_button(tutorial_primary_button_rect(sz), "JOUER EPISODE 1" if success else "REESSAYER", accent)
	_draw_action_button(tutorial_secondary_button_rect(sz), "REFAIRE" if success else "QUITTER", Color(0.72, 0.82, 1.0))

func _center(text: String, sz: Vector2, dy: float, h := 24) -> void:
	draw_string(_font, Vector2(0, sz.y / 2.0 + dy), text, HORIZONTAL_ALIGNMENT_CENTER, sz.x, h, Color(1, 1, 1))

func _draw_medal_toast(sz: Vector2, top_y: float) -> void:
	if medal_toast_t <= 0.0 or medal_toast_title == "":
		return
	var alpha := clampf(medal_toast_t / 0.55, 0.0, 1.0)
	var w := minf(720.0, sz.x - 24.0)
	var h := clampf(sz.y * 0.092, 62.0, 82.0)
	var y := top_y + clampf(sz.y * 0.092, 68.0, 96.0)
	var panel := Rect2(Vector2((sz.x - w) * 0.5, y), Vector2(w, h))
	draw_rect(panel.grow(5.0), Color(1.0, 0.68, 0.12, 0.08 * alpha), true)
	draw_rect(panel, Color(0.005, 0.010, 0.024, 0.92 * alpha), true)
	draw_rect(panel, Color(1.0, 0.76, 0.22, 0.90 * alpha), false, 2.0)
	draw_string(_fontB, Vector2(panel.position.x, panel.position.y + panel.size.y * 0.39), medal_toast_title, HORIZONTAL_ALIGNMENT_CENTER, panel.size.x, int(clampf(panel.size.y * 0.28, 16.0, 24.0)), Color(1.0, 0.94, 0.72, alpha))
	draw_string(_font, Vector2(panel.position.x + 5.0, panel.position.y + panel.size.y * 0.75), medal_toast_detail, HORIZONTAL_ALIGNMENT_CENTER, panel.size.x - 10.0, int(clampf(minf(panel.size.y * 0.22, panel.size.x * 0.030), 12.0, 18.0)), Color(0.92, 0.96, 1.0, alpha))

var show_fps := false   # diagnostic --fps : compteur en haut au centre (vérifier le 60 fps sur device)

func _draw() -> void:
	if game == null or _font == null:
		return
	if show_fps:
		var fsz := get_viewport_rect().size
		var fps := int(Engine.get_frames_per_second())
		# EN BAS AU CENTRE (demande David) — tout au bord, sous le score, discret
		var fps_y := fsz.y - 8.0
		if touch_mode and String(game.status) in ["ready", "playing", "paused"]:
			fps_y = minf(fps_y, game_action_row_top(fsz) - 7.0)
		draw_string(_fontB, Vector2(0, fps_y), "%d fps" % fps, HORIZONTAL_ALIGNMENT_CENTER, fsz.x, 16, Color(0.4, 1.0, 0.5) if fps >= 58 else Color(1.0, 0.5, 0.3))
	if editor_active:
		return   # l'ÉDITEUR dessine son propre HUD (level_editor.gd) → on masque tout le HUD de jeu
	var sz := get_viewport_rect().size   # taille réelle de l'écran (le Control en CanvasLayer n'a pas de rect fiable)
	if game.status == "title" or game.status == "intro":
		_draw_title(sz)
		_draw_admin_badge(sz, true)
		if chapter_map_open:
			_draw_chapter_map(sz)
			_boot_fade(sz)
			return
		_draw_hud_buttons(sz)
		if tutorial_open:
			_draw_tutorial(sz)
		if paywall_open:
			_draw_paywall(sz)
		_boot_fade(sz)
		return
	# SAFE-AREA : on décale TOUT le HUD sous la zone sûre (Dynamic Island / encoche / barre d'état).
	var safe := DisplayServer.get_display_safe_area()
	var topY: float = maxf(float(safe.position.y), sz.y * 0.012) + sz.y * 0.006
	var mx := sz.x * 0.05
	var silver := Color(0.85, 0.87, 0.95)   # HUD en argent (fidélité Amiga)
	# STAGE (haut-gauche)
	var hs := int(sz.y * 0.036 * _hud_k())
	draw_string(_font, Vector2(mx, topY + hs), "STAGE %d" % game.stage(), HORIZONTAL_ALIGNMENT_LEFT, -1, hs, silver)
	var orient_r := _draw_orientation_chip(sz, topY, hs)
	if demo:
		var demo_y := orient_r.position.y + orient_r.size.y + clampf(sz.y * 0.026, 15.0, 25.0) \
			if orient_r.size.y > 0.0 else topY + float(hs) + clampf(sz.y * 0.030, 18.0, 28.0)
		_ctext(sz, "DÉMO", demo_y, int(clampf(sz.y * 0.024, 14.0, 24.0)), Color(1, 1, 0.3))
	# TEMPS (haut-droite)
	var tm := "%03d" % int(maxf(0.0, game.stageTime))
	var tmh := sz.y * 0.035 * _hud_k()
	_draw_led(sz.x - mx - _led_w(tm.length(), tmh), topY + sz.y * 0.003, tm, tmh, Color(1.0, 0.55, 0.12))
	# SCORE LED (bas-centre) — cascade + pop à chaque gain (scale + flash blanc bref).
	var sc := str(_scoreShown)
	var popK: float = 1.0 + 0.14 * clampf(_scorePopT / 0.22, 0.0, 1.0)   # 1.0 idle → 1.14 au pop
	var scCol := Color(1.0, 0.16, 0.10).lerp(Color(1.0, 0.9, 0.8), clampf(_scorePopT / 0.22, 0.0, 1.0) * 0.6)
	var score_rect := game_score_rect(sz, sc.length())
	draw_set_transform(Vector2(score_rect.get_center().x, score_rect.position.y), 0.0, Vector2(popK, popK))
	_draw_led(-score_rect.size.x * 0.5, 0.0, sc, score_rect.size.y, scCol)
	draw_set_transform(Vector2.ZERO, 0.0, Vector2.ONE)
	# COMBO (sous le temps, droite) : « ×N » + barre de timer (comboTimer/3s) qui se vide. Visible si combo>1.
	if game.combo > 1:
		var clab := "×%d" % game.combo
		var csize := int(sz.y * 0.028 * _hud_k())
		var cy := topY + tmh + sz.y * 0.030
		draw_string(_fontB, Vector2(sz.x - mx - _str_w(clab, csize), cy), clab, HORIZONTAL_ALIGNMENT_LEFT, -1, csize, Color(1.0, 0.7, 0.2))
		# barre du timer de combo (se vide sur 3 s) sous le ×N — vire OR → ROUGE sur les 1,5 dernières s (urgence)
		var barW := sz.x * 0.16
		var barH := sz.y * 0.006
		var barX := sz.x - mx - barW
		var barY := cy + csize * 0.3
		var urg: float = clampf(1.0 - game.comboTimer / 1.5, 0.0, 1.0)
		var barCol := Color(1.0, 0.7, 0.2).lerp(Color(1.0, 0.15, 0.1), urg)
		draw_rect(Rect2(barX, barY, barW, barH), Color(barCol.r, barCol.g, barCol.b, 0.25), true)
		var frac: float = clampf(game.comboTimer / 3.0, 0.0, 1.0)
		draw_rect(Rect2(barX, barY, barW * frac, barH), barCol, true)
	# VIES = toutes les billes chrome accumulées, jamais de multiplicateur caché.
	_draw_lives(sz, mx, topY, hs)
	_draw_medal_toast(sz, topY)
	var st: String = game.status
	if tutorial_mode and (tutorial_complete or tutorial_failed):
		_draw_tutorial_outcome(sz)
	elif st == "ready":
		_center("TOUCHE POUR LANCER", sz, 0, int(sz.x * 0.068))
		if tutorial_mode:
			_draw_tutorial_coach(sz)
	elif st == "playing" and tutorial_mode:
		_draw_tutorial_coach(sz)
	elif st == "paused":
		_draw_overlay(sz, "PAUSE", Color(0.4, 0.8, 1.0), Color(0.1, 0.5, 1.0), -1)
	elif st == "gameover":
		var danger := _danger()
		_draw_overlay(sz, "GAME OVER", danger, Color(danger.r, danger.g * 0.72, danger.b * 0.72), game.stage())
	elif st == "win":
		_draw_overlay(sz, "ULTIMATE LIGHT", Color(1.0, 0.85, 0.3), Color(1.0, 0.55, 0.05), game.stage())
	_draw_vignette(sz)
	_draw_hud_buttons(sz)
	_draw_admin_badge(sz, false)
	if paywall_open:
		_draw_paywall(sz)
	_boot_fade(sz)

func _draw_admin_badge(sz: Vector2, on_title: bool) -> void:
	if not admin_active:
		return
	var w := clampf(sz.x * 0.18, 104.0, 132.0)
	var h := 23.0
	var y := _safe_top(sz) + (3.0 if on_title else 52.0)
	var r := Rect2(Vector2((sz.x - w) * 0.5, y), Vector2(w, h))
	var cyan := Color(0.15, 0.95, 1.0)
	draw_rect(r, Color(0.005, 0.018, 0.045, 0.78), true)
	draw_rect(r, Color(cyan.r, cyan.g, cyan.b, 0.72), false, 1.0)
	draw_string(_fontB, Vector2(r.position.x, r.position.y + 16.0), "ADMIN LOCAL", HORIZONTAL_ALIGNMENT_CENTER, r.size.x, 12, Color(0.74, 0.98, 1.0, 0.92))

## VIGNETTE : dégradé radial sombre aux bords (focus sur le centre du couloir) — juice présent en 2D
## (render/fx.gd) mais manquant en 3D. Subtile en jeu ; renforcée au hit-stop (tension) et au boost.
var _vignetteTex: GradientTexture2D = null
func _draw_vignette(sz: Vector2) -> void:
	if game == null:
		return
	if game.status != "playing":
		return
	# intensité : base + hit-stop (franc) + boost (doux). Plafonnée pour ne pas noircir l'écran.
	var intensity: float = (0.16 if reduced_fx else 0.28) + clampf(game.hitStopT * (1.2 if reduced_fx else 4.0), 0.0, 0.18) + clampf(_boost_fov_of(game), 0.0, 0.04 if reduced_fx else 0.10)
	intensity = clampf(intensity, 0.0, 0.5)
	if intensity < 0.02:
		return
	if _vignetteTex == null:
		var gt := Gradient.new()
		gt.set_offset(0, 0.0); gt.set_color(0, Color(0, 0, 0, 1.0))
		gt.set_offset(1, 1.0); gt.set_color(1, Color(0, 0, 0, 0.0))
		gt.set_offset(0, 0.55); gt.set_color(0, Color(0, 0, 0, 0.0))   # centre transparent jusqu'à 55%
		gt.set_offset(1, 1.0); gt.set_color(1, Color(0, 0, 0, 1.0))   # bordure opaque
		_vignetteTex = GradientTexture2D.new()
		_vignetteTex.gradient = gt
		_vignetteTex.fill = GradientTexture2D.FILL_RADIAL
		_vignetteTex.fill_from = Vector2(0.5, 0.5)
		_vignetteTex.fill_to = Vector2(1.0, 0.5)
		_vignetteTex.width = 4
		_vignetteTex.height = 4
	# on couvre l'écran ; l'alpha global pilote l'intensité (modulate).
	draw_set_transform(Vector2.ZERO, 0.0, Vector2(sz.x / 4.0, sz.y / 4.0))
	draw_texture(_vignetteTex, Vector2.ZERO, Color(1, 1, 1, intensity))
	draw_set_transform(Vector2.ZERO, 0.0, Vector2.ONE)

## Proxy vers le _boostFov du main3d (intensité de vignette au boost). Évite un couplage direct ;
## on lit le FOV courant vs base si disponible, sinon 0.
func _boost_fov_of(g) -> float:
	# _boostFov est interne à main3d ; on l'estime via boostFx (présence de boost = ~intensité max).
	return 1.0 if g.boostFx else 0.0

## ÉCRAN DE CHARGEMENT : noir plein ~0.6s (le temps que la sonde de réflexion remplisse la bille chrome,
## sinon boule mate moche), puis fondu de 0.55s → on n'affiche le jeu qu'une fois bien chargé.
func _boot_fade(sz: Vector2) -> void:
	if _bootMs < 0:
		_bootMs = Time.get_ticks_msec()
	var boot := float(Time.get_ticks_msec() - _bootMs) / 1000.0
	if boot >= 1.15:
		return
	var a: float = 1.0 if boot < 0.6 else clampf(1.0 - (boot - 0.6) / 0.55, 0.0, 1.0)
	draw_rect(Rect2(Vector2.ZERO, sz), Color(0.02, 0.02, 0.05, a))
	var fnt: Font = _fontB if _fontB != null else _font
	if fnt != null:
		# (titre « RICOCHEY » retiré de l'écran de chargement — demandé par David ; on garde juste « chargement… »)
		var dh := int(sz.y * 0.028)
		var dw := fnt.get_string_size("chargement…", HORIZONTAL_ALIGNMENT_LEFT, -1, dh).x
		draw_string(fnt, Vector2((sz.x - dw) * 0.5, sz.y * 0.56), "chargement…", HORIZONTAL_ALIGNMENT_LEFT, -1, dh, Color(0.5, 0.65, 0.85, a))
