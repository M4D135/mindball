## hud3d.gd — HUD 2D (CanvasLayer/Control) par-dessus la scène 3D. Score/temps en LED rouge
## 7-segments, vies en sphères métal, annonces (titre/ready/pause/gameover/win/démo). Fidélité Amiga.
extends Control

var game = null   # injecté par main3d.gd
var demo := false
var editor_active := false
var campaign_mode := "official"
var official_count := 50
var generated_count := 50
var personal_count := 0
var options_open := false
var difficulty := 1
var _font: Font
var _fontB: Font           # variante GRASSE pour le logo titre
var _titleArt: Texture2D   # artwork synthwave de l'écran titre (SVG importé)
const VERSION := "build 92"   # bas de l'écran titre — juste le build (à BUMPER à chaque déploiement)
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
	if ResourceLoader.exists("res://title_art.svg"):
		_titleArt = load("res://title_art.svg")

func _process(dt: float) -> void:
	# SCORE cascade : interpole vers game.score (pop si gain) — juice sur le compteur LED.
	if game != null:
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
	# Sous-texte PULSÉ (rejouer / reprendre).
	var pulse := 0.55 + 0.45 * sin(t * 3.5)
	var sub := "TAP POUR REJOUER" if not is_pause else "TAP POUR REPRENDRE"
	_ctext(sz, sub, sz.y * 0.66, int(sz.x * 0.058), Color(1, 1, 1, pulse))

## ÉCRAN TITRE : la SCÈNE 3D live (grosse bille chrome dans le couloir, vue à l'épaule) sert de fond.
## Logo propre, respiration centrale, mode lisible en bas. La scène 3D reste le vrai fond.
func _draw_title(sz: Vector2) -> void:
	var t: float = game.time
	var cyan := Color(0.05, 0.92, 1.0)
	var magenta := Color(1.0, 0.12, 0.78)
	var violet := Color(0.56, 0.28, 1.0)
	var glow := Color(0.20, 1.65, 2.45)
	draw_rect(Rect2(Vector2.ZERO, sz), Color(0.005, 0.006, 0.026, 0.28), true)
	draw_rect(Rect2(Vector2.ZERO, Vector2(sz.x, sz.y * 0.34)), Color(0.0, 0.0, 0.025, 0.70), true)
	draw_rect(Rect2(Vector2(0, sz.y * 0.78), Vector2(sz.x, sz.y * 0.22)), Color(0.0, 0.0, 0.020, 0.74), true)
	for i in range(7):
		var yy := sz.y * (0.62 + float(i) * 0.045)
		var a := 0.19 - float(i) * 0.018
		draw_line(Vector2(sz.x * 0.10, yy), Vector2(sz.x * 0.90, yy), Color(cyan.r, cyan.g, cyan.b, a), 1.0)
	for side in [-1.0, 1.0]:
		var side_f := float(side)
		var x0: float = sz.x * (0.5 + side_f * 0.06)
		var x1: float = sz.x * (0.5 + side_f * 0.43)
		draw_line(Vector2(x0, sz.y * 0.63), Vector2(x1, sz.y * 0.95), Color(magenta.r, magenta.g, magenta.b, 0.18), 2.0)
	draw_line(Vector2(sz.x * 0.10, sz.y * 0.088), Vector2(sz.x * 0.90, sz.y * 0.088), Color(cyan.r, cyan.g, cyan.b, 0.40), 2.0)
	draw_line(Vector2(sz.x * 0.22, sz.y * 0.225), Vector2(sz.x * 0.78, sz.y * 0.225), Color(magenta.r, magenta.g, magenta.b, 0.34), 2.0)
	var logo_h := int(clampf(sz.x * 0.145, 54.0, sz.y * 0.090))
	for dx in [-3.0, 3.0]:
		draw_string(_fontB, Vector2(dx, sz.y * 0.165), "RICOCHEY", HORIZONTAL_ALIGNMENT_CENTER, sz.x, logo_h, Color(magenta.r, magenta.g, magenta.b, 0.34))
	_neon(sz, "RICOCHEY", sz.y * 0.165, logo_h, Color(0.96, 0.99, 1.0), glow)
	draw_line(Vector2(sz.x * 0.30, sz.y * 0.188), Vector2(sz.x * 0.70, sz.y * 0.188), Color(violet.r, violet.g, violet.b, 0.28), 1.0)
	var pulse := 0.62 + 0.38 * sin(t * 3.0)
	var cta_h := int(clampf(sz.x * 0.052, 22.0, sz.y * 0.038))
	_ctext(sz, "TOUCHE POUR JOUER", sz.y * 0.275, cta_h, Color(1, 1, 1, pulse))
	_draw_title_mode_buttons(sz)
	_ctext(sz, VERSION, sz.y * 0.965, int(clampf(sz.x * 0.030, 12.0, sz.y * 0.024)), Color(0.62, 0.72, 0.88, 0.65))   # version en bas
	if demo:
		_ctext(sz, "DÉMO", sz.y * 0.055, int(clampf(sz.x * 0.036, 14.0, sz.y * 0.028)), Color(1, 1, 0.3))

func _safe_bottom(sz: Vector2) -> float:
	var safe := DisplayServer.get_display_safe_area()
	var b := minf(sz.y, float(safe.position.y + safe.size.y))
	return sz.y if safe.size.y <= 0 or b <= 0.0 else b

func editor_button_rect(sz: Vector2) -> Rect2:
	var y := _safe_bottom(sz) - 68.0
	return Rect2(Vector2(16.0, y), Vector2(138.0, 52.0))

func quit_button_rect(sz: Vector2) -> Rect2:
	var y := _safe_bottom(sz) - 68.0
	return Rect2(Vector2(maxf(170.0, sz.x - 132.0), y), Vector2(116.0, 52.0))

func title_mode_button_rect(which: String, sz: Vector2) -> Rect2:
	var gap := 9.0
	var h := 48.0
	var w := minf(380.0, sz.x - 44.0)
	var x := maxf(16.0, (sz.x - w) * 0.5)
	var idx := {"official": 0, "generated": 1, "infinite": 2, "personal": 3}.get(which, 0)
	return Rect2(Vector2(x, _safe_bottom(sz) - 291.0 + float(idx) * (h + gap)), Vector2(w, h))

func options_button_rect(sz: Vector2) -> Rect2:
	return Rect2(Vector2(maxf(170.0, sz.x - 154.0), _safe_bottom(sz) - 68.0), Vector2(138.0, 52.0))

func option_choice_rect(which: String, sz: Vector2) -> Rect2:
	var gap := 8.0
	var w := minf(118.0, (sz.x - 56.0) / 3.0)
	var x := maxf(16.0, (sz.x - (w * 3.0 + gap * 2.0)) * 0.5)
	var idx := {"easy": 0, "normal": 1, "hard": 2}.get(which, 1)
	return Rect2(Vector2(x + float(idx) * (w + gap), _safe_bottom(sz) - 357.0), Vector2(w, 42.0))

func _draw_action_button(r: Rect2, text: String, accent: Color) -> void:
	draw_rect(r, Color(0.015, 0.025, 0.040, 0.86), true)
	draw_rect(r, Color(accent.r, accent.g, accent.b, 0.82), false, 2.0)
	draw_line(r.position + Vector2(8.0, 5.0), r.position + Vector2(r.size.x - 8.0, 5.0), Color(accent.r, accent.g, accent.b, 0.30), 1.0)
	var h := int(maxf(18.0, r.size.y * 0.42))
	draw_string(_fontB, Vector2(r.position.x, r.position.y + r.size.y * 0.64), text, HORIZONTAL_ALIGNMENT_CENTER, r.size.x, h, Color(0.94, 0.98, 1.0))

func _draw_title_mode_buttons(sz: Vector2) -> void:
	var official := title_mode_button_rect("official", sz)
	var generated := title_mode_button_rect("generated", sz)
	var infinite := title_mode_button_rect("infinite", sz)
	var personal := title_mode_button_rect("personal", sz)
	_draw_action_button(official, "OFFICIAL %d" % official_count, Color(0.30, 0.95, 1.0))
	_draw_action_button(generated, "IA %d" % generated_count, Color(0.52, 1.0, 0.35))
	_draw_action_button(infinite, "INFINI", Color(0.92, 0.50, 1.0))
	_draw_action_button(personal, "MES LEVELS %d" % personal_count, Color(1.0, 0.64, 0.22))
	var active := official
	if campaign_mode == "generated":
		active = generated
	elif campaign_mode == "infinite":
		active = infinite
	elif campaign_mode == "personal":
		active = personal
	draw_rect(active.grow(3.0), Color(1.0, 1.0, 1.0, 0.78), false, 2.0)
	if options_open:
		var labels := {"easy": "COOL", "normal": "NORMAL", "hard": "DUR"}
		for k in ["easy", "normal", "hard"]:
			var rr := option_choice_rect(k, sz)
			var idx: int = int({"easy": 0, "normal": 1, "hard": 2}[k])
			_draw_action_button(rr, labels[k], Color(0.72, 0.78, 1.0))
			if difficulty == idx:
				draw_rect(rr.grow(2.0), Color(1.0, 1.0, 1.0, 0.72), false, 2.0)

func _draw_hud_buttons(sz: Vector2) -> void:
	if editor_active:
		return
	_draw_action_button(editor_button_rect(sz), "ATELIER" if String(game.status) in ["title", "intro"] else "EDITEUR", Color(0.20, 0.85, 1.0))
	if String(game.status) in ["title", "intro"]:
		_draw_action_button(options_button_rect(sz), "OPTIONS", Color(0.70, 0.74, 1.0))
	if String(game.status) in ["ready", "playing", "paused"]:
		_draw_action_button(quit_button_rect(sz), "QUIT", Color(1.0, 0.32, 0.24))

func _center(text: String, sz: Vector2, dy: float, h := 24) -> void:
	draw_string(_font, Vector2(0, sz.y / 2.0 + dy), text, HORIZONTAL_ALIGNMENT_CENTER, sz.x, h, Color(1, 1, 1))

var show_fps := false   # diagnostic --fps : compteur en haut au centre (vérifier le 60 fps sur device)

func _draw() -> void:
	if game == null or _font == null:
		return
	if show_fps:
		var fsz := get_viewport_rect().size
		var fps := int(Engine.get_frames_per_second())
		# EN BAS AU CENTRE (demande David) — tout au bord, sous le score, discret
		draw_string(_fontB, Vector2(0, fsz.y - 8), "%d fps" % fps, HORIZONTAL_ALIGNMENT_CENTER, fsz.x, 16, Color(0.4, 1.0, 0.5) if fps >= 58 else Color(1.0, 0.5, 0.3))
	if editor_active:
		return   # l'ÉDITEUR dessine son propre HUD (level_editor.gd) → on masque tout le HUD de jeu
	var sz := get_viewport_rect().size   # taille réelle de l'écran (le Control en CanvasLayer n'a pas de rect fiable)
	if game.status == "title" or game.status == "intro":
		_draw_title(sz)
		_draw_hud_buttons(sz)
		_boot_fade(sz)
		return
	# SAFE-AREA : on décale TOUT le HUD sous la zone sûre (Dynamic Island / encoche / barre d'état).
	var safe := DisplayServer.get_display_safe_area()
	var topY: float = maxf(float(safe.position.y), sz.y * 0.012) + sz.y * 0.006
	var mx := sz.x * 0.05
	var silver := Color(0.85, 0.87, 0.95)   # HUD en argent (fidélité Amiga)
	# STAGE (haut-gauche)
	var hs := int(sz.y * 0.036)
	draw_string(_font, Vector2(mx, topY + hs), "STAGE %d" % game.stage(), HORIZONTAL_ALIGNMENT_LEFT, -1, hs, silver)
	if demo:
		_ctext(sz, "DÉMO", topY + hs, int(clampf(sz.y * 0.030, 18.0, 34.0)), Color(1, 1, 0.3))
	# TEMPS (haut-droite)
	var tm := "%03d" % int(maxf(0.0, game.stageTime))
	var tmh := sz.y * 0.035
	_draw_led(sz.x - mx - _led_w(tm.length(), tmh), topY + sz.y * 0.003, tm, tmh, Color(1.0, 0.55, 0.12))
	# SCORE LED (bas-centre) — cascade + pop à chaque gain (scale + flash blanc bref).
	var sc := str(_scoreShown)
	var sch := sz.y * 0.050
	var popK: float = 1.0 + 0.14 * clampf(_scorePopT / 0.22, 0.0, 1.0)   # 1.0 idle → 1.14 au pop
	var scCol := Color(1.0, 0.16, 0.10).lerp(Color(1.0, 0.9, 0.8), clampf(_scorePopT / 0.22, 0.0, 1.0) * 0.6)
	var safeBottom := float(safe.position.y + safe.size.y)
	if safe.size.y <= 0:
		safeBottom = sz.y
	var scoreY := minf(safeBottom - sz.y * 0.090, sz.y * 0.905)
	draw_set_transform(Vector2(sz.x * 0.5, scoreY), 0.0, Vector2(popK, popK))
	_draw_led(-_led_w(sc.length(), sch) * 0.5, 0.0, sc, sch, scCol)
	draw_set_transform(Vector2.ZERO, 0.0, Vector2.ONE)
	# COMBO (sous le temps, droite) : « ×N » + barre de timer (comboTimer/3s) qui se vide. Visible si combo>1.
	if game.combo > 1:
		var clab := "×%d" % game.combo
		var csize := int(sz.y * 0.028)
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
	# VIES = mini billes chrome, PACKÉES juste sous STAGE (à gauche) ; au-delà de 6 → « ×N ».
	var lr := sz.y * 0.0145
	var ly := topY + float(hs) + sz.y * 0.022 + lr
	var shown: int = mini(game.lives, 6)
	for i in range(shown):
		_orb(Vector2(mx + lr + i * lr * 2.6, ly), lr, Color(0.80, 0.82, 0.90))
	if game.lives > 6:
		draw_string(_font, Vector2(mx + lr + shown * lr * 2.6 + lr, ly + lr * 0.6), "×%d" % game.lives, HORIZONTAL_ALIGNMENT_LEFT, -1, int(sz.y * 0.030), Color(0.85, 0.9, 1.0))
	var st: String = game.status
	if st == "ready":
		_center("TOUCHE POUR LANCER", sz, 0, int(sz.x * 0.068))
	elif st == "paused":
		_draw_overlay(sz, "PAUSE", Color(0.4, 0.8, 1.0), Color(0.1, 0.5, 1.0), -1)
	elif st == "gameover":
		_draw_overlay(sz, "GAME OVER", Color(1.0, 0.3, 0.4), Color(1.0, 0.05, 0.2), game.stage())
	elif st == "win":
		_draw_overlay(sz, "ULTIMATE LIGHT", Color(1.0, 0.85, 0.3), Color(1.0, 0.55, 0.05), game.stage())
	_draw_vignette(sz)
	_draw_hud_buttons(sz)
	_boot_fade(sz)

## VIGNETTE : dégradé radial sombre aux bords (focus sur le centre du couloir) — juice présent en 2D
## (render/fx.gd) mais manquant en 3D. Subtile en jeu ; renforcée au hit-stop (tension) et au boost.
var _vignetteTex: GradientTexture2D = null
func _draw_vignette(sz: Vector2) -> void:
	if game == null:
		return
	if game.status != "playing":
		return
	# intensité : base + hit-stop (franc) + boost (doux). Plafonnée pour ne pas noircir l'écran.
	var intensity: float = 0.28 + clampf(game.hitStopT * 4.0, 0.0, 0.18) + clampf(_boost_fov_of(game), 0.0, 0.10)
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
