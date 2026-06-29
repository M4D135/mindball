## main3d.gd — RENDU 3D NATIF (cible iOS Forward Mobile/Metal). Fait tourner le CŒUR déterministe
## (Game.step) et place de vrais nœuds 3D aux coordonnées de la projection (DESIGN_DOC §3).
## Couloir 4 parois UNSHADED (flat Amiga, zéro glow/GI) + anneaux + murs (gates, multi-cartes, boss/
## brick) + obstacles (boss/bumper/guillotine/électrique/brique/coin) + power-ups filaires + aimants
## + bille métal + raquette/ennemi cadre + HUD LED. Profondeur correcte : remplissages OPAQUES
## (z-buffer) ; lignes/wireframes TRANSPARENTS par-dessus (accumulés puis émis si non vides).
## Commandes : flèches/ZQSD = raquette · clic gauche/Entrée = avancer · Maj/clic droit = boost
##             Espace = lancer · R = rejouer · P = pause · D = démo · E = mode (titre).
extends Node3D

const C := preload("res://core/constants.gd")
const Game := preload("res://core/game.gd")
const Level := preload("res://core/level.gd")
const InputState := preload("res://core/input_state.gd")
const DemoBot := preload("res://core/demo_bot.gd")
const Hud3D := preload("res://hud3d.gd")
const AudioFx := preload("res://platform/audio.gd")

const S := 0.01
const RING_SPACING := 220.0
const DRAW := C.DRAW_DISTANCE * 1.55   # RENDU bien plus loin que le gameplay → tout est déjà dessiné au fond
                                       # (objets lointains sombres/petits), plus de pop-in/clipping qui apparaît.

var game: Game
var inp: InputState
var demo := false
var _titleSinceMs := -1   # horloge réelle (ms) d'entrée sur le titre oisif → bascule démo à +10s (attract arcade)
var _attract := false     # true = démo lancée par inactivité (vs --demo en ligne de commande)
var _prev := {}
# --- MULTITOUCH (iPhone) : 1 tap=lancer · 1 doigt=raquette (drag relatif) · 2=avancer · 3=boost ---
var _touches := {}
var _firstTouch := -1
var _dragFrom := Vector2.ZERO
var _dragPad := Vector2.ZERO
var _tapT := 0.0
var _tapMoved := 0.0
var _pendingTap := false
var _touchMode := false

var cam: Camera3D
var _env: Environment
var _corridor: MeshInstance3D
var _corridor_mat: ShaderMaterial
var _fills: MeshInstance3D
var _lines: MeshInstance3D
var _fxAdd: MeshInstance3D   # mesh ADDITIF (god-rays, wall-bounce, SSR, flash)
var _aoMesh: MeshInstance3D  # mesh transparent SOMBRE (occlusion ambiante coins)
var _specMesh: MeshInstance3D   # spéculaire bille (additif no_depth_test)
var _shadowMesh: MeshInstance3D   # ombres de contact (blobs sombres sur le sol sous balle/obstacles)
var _paddleMesh: MeshInstance3D    # cadre lumineux fin (outline)
var _paddleGlass: MeshInstance3D   # vitre translucide teintée (on voit le couloir au travers)
var _ball: MeshInstance3D
var _refProbe: ReflectionProbe   # sonde de réflexion qui suit la bille → reflets du couloir néon
var _ballMat: StandardMaterial3D # matériau de la bille (look modifié selon le thème)
var _ballMeshNormal: Mesh        # sphère lisse chrome (défaut)
var _ballMeshDisco: Mesh         # sphère basse-réso = FACETTES (boule disco)
var _ballcam := false            # mode gros-plan d'inspection de la bille (--ballcam)
var _forceBoostShot := false     # debug/capture : maintient le FOV boost pendant --shot
var _stageVP: SubViewport        # rend « STAGE N » en TEXTURE (pas d'overlay texte qui clignote)
var _stageLbl: Label
var _stageMesh: MeshInstance3D   # quad portant la texture, sur UN SEUL mur par stage (intégré)
var _markerStage := -1           # stage dont on a fixé le mur-marqueur
var _markerZ := 0.0              # z du mur unique portant le nom du stage
var _banner: Label3D
var _hud
var audio
var _prevStatus := ""

# accumulateurs de géométrie (vidés/remplis chaque frame puis émis si non vides)
var _fv := PackedVector3Array()
var _fc := PackedColorArray()
var _lv := PackedVector3Array()
var _lc := PackedColorArray()
var _xv := PackedVector3Array()
var _xc := PackedColorArray()
var _av := PackedVector3Array()
var _ac := PackedColorArray()
var _trail: Array = []   # historique des positions ABSOLUES de la bille (trail)
var _particles: Array = []   # particules cosmétiques {p:Vector3 abs, v:Vector3, life:float, col:Color}
var _shocks: Array = []      # anneaux de choc {x,y,z,t0,col} émis aux rebonds/casses
var _flashT := 0.0           # flash d'impact (gros chocs)
var _loseFlashT := 0.0       # flash ROUGE plein cadre à la perte de vie (distinct du flash blanc)
var _lastShockT := -1.0      # throttle des anneaux de choc (anti-accumulation)
var _shakeT := 0.0           # screen-shake restant
var _camZ := 0.0             # distance caméra (recalculée pour le FOV élargi, garde le plein écran)
var _camXY := Vector2.ZERO   # position latérale lissée de la caméra (se décale vers le trou du prochain mur)
var _boostFov := 0.0         # FOV punch DOUX au boost (smoothing) : sensation de vitesse sans faire bouger les bords
const FOV_WIDEN := 1.15      # champ de vision élargi (demande David « augmente le foc »)
const BOOST_FOV_DEG := 120.0 # boost lisible : FOV total vise au moins 120° sans révéler les bords noirs
const OBSTACLE_NEAR_KEEP_Z := 420.0 # garde les obstacles visibles jusqu'à passer vraiment devant la caméra
var _padHitT := -10.0        # instant du dernier impact raquette (squash & stretch)
var _prevPowerKind := ""     # suivi du power-up pour la couleur du cadre
var _powerColorT := -10.0    # instant du dernier power-up ramassé (flash couleur du cadre)

func _ready() -> void:
	C.set_world_mode(true, 1.6)
	# PLEIN ÉCRAN : on adapte la LARGEUR du couloir au ratio réel de l'écran (sinon la section 3:4
	# ne remplit pas un écran portrait très allongé → bandes / boîte au milieu). Avec la caméra cadrée
	# hauteur, section = ratio écran ⟹ le couloir remplit tout l'écran, raquette entièrement visible.
	var _vp := get_viewport().get_visible_rect().size
	if _vp.y > 0.0:
		var aspect: float = _vp.x / _vp.y
		C.HALF_W = clampi(int(round(float(C.HALF_H) * aspect)), 200, 360)
	C.PADDLE_W_SCALE = float(C.HALF_W) / 360.0   # raquette ~37% de la largeur du couloir (comme l'original)
	game = Game.new()
	game.set_world_size(float(C.HALF_W), float(C.HALF_H))   # physique alignée sur le tunnel réellement affiché
	game.set_seed("RICOCHEY")
	game.enableMultiWalls = true
	game.enableEnemyPaddle = true
	game.status = "title"
	inp = InputState.new()
	_build_environment()
	_build_camera()
	_build_dynamic()
	_build_ball()
	_build_stage_banner()
	_build_hud()
	# QUALITÉ : anti-aliasing 4x (bille/arêtes lisses) — rendu net façon 4k.
	get_viewport().msaa_3d = Viewport.MSAA_4X
	get_viewport().screen_space_aa = Viewport.SCREEN_SPACE_AA_SMAA      # AA REMIS
	get_viewport().use_taa = false
	get_viewport().scaling_3d_mode = Viewport.SCALING_3D_MODE_BILINEAR
	get_viewport().scaling_3d_scale = 1.0                              # rendu 3D à 100 % (net)
	audio = AudioFx.new()
	add_child(audio)
	audio.set_music_mode(game.status)   # musique titre
	_prevStatus = game.status
	var _uargs := OS.get_cmdline_user_args()
	if "--ballcam" in _uargs:
		_ballcam = true
	if "--boost-shot" in _uargs:
		_forceBoostShot = true
	var startStage := 1
	for a in _uargs:
		if a.begins_with("--stage="):
			startStage = maxi(1, int(a.substr(8)))
	var _startZ := float(startStage - 1) * C.STAGE_SPAN
	if "--nearend" in _uargs:   # debug : démarre juste avant une frontière (pour voir le panneau STAGE)
		_startZ = float(startStage) * C.STAGE_SPAN - 4500.0
	for a in _uargs:
		if a.begins_with("--shotz="):
			_startZ = a.substr(8).to_float()   # placement DIRECT en z (pour capturer un mur précis)
	var forceTitleShot := "--title" in _uargs or "--title-screen" in _uargs
	if ("--demo" in _uargs or "--shot" in _uargs) and not forceTitleShot:   # attract/capture
		game.start_game(1, _startZ)
		demo = true
	elif forceTitleShot:
		game.status = "title"
		demo = false
	if "--shot" in _uargs:
		_shot_capture()
	if "--record" in _uargs:        # enregistre une suite de frames de la démo → GIF/vidéo (sans triche)
		game.start_game(1, _startZ)
		demo = true
		_record_loop()

## Mode capture : joue 2,5 s puis sauve un PNG du framebuffer (rendu Metal) et quitte.
func _shot_capture() -> void:
	var path := "/tmp/ricochey3d.png"
	var wait := 6.0
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--shotpath="):
			path = a.substr(11)
		elif a.begins_with("--shotwait="):
			wait = maxf(1.4, a.substr(11).to_float())   # >1.4s pour dépasser le fondu de chargement
	await get_tree().create_timer(wait).timeout
	await RenderingServer.frame_post_draw
	var img := get_viewport().get_texture().get_image()
	if img != null:
		img.save_png(path)
		print("SHOT_OK stage=%d gates=%d obstacles=%d -> %s" % [game.stage(), game.gates.size(), game.obstacles.size(), path])
	else:
		print("SHOT_FAIL no image")
	get_tree().quit()

## Enregistre une frame du rendu sur N pendant la démo → PNG dans /tmp/rec/ (pour assembler un GIF/vidéo).
func _record_loop() -> void:
	var dr := DirAccess.open("/tmp")
	if dr != null and not dr.dir_exists("rec"):
		dr.make_dir("rec")
	var saved := 0
	var frame := 0
	while saved < 480:
		await RenderingServer.frame_post_draw
		frame += 1
		if frame % 10 == 0:   # 1 frame sur 10 (≈6 fps capturés sur 60 fps de jeu)
			var img := get_viewport().get_texture().get_image()
			if img != null:
				img.resize(264, 572)
				img.save_png("/tmp/rec/rec%04d.png" % saved)
				saved += 1
				if saved % 60 == 0:
					print("REC %d frames" % saved)
	print("REC DONE %d" % saved)
	get_tree().quit()

# --------------------------------------------------------------- SETUP
func _build_environment() -> void:
	var env := Environment.new()
	# SKY procédural sombre coloré = base de réflexion GRATUITE pour le chrome (sinon centre noir).
	# Toutes composantes < 1.0 → ne déclenche PAS le glow (seuil 1.0), le fond reste un void noir.
	var skymat := ProceduralSkyMaterial.new()
	skymat.sky_top_color = Color(0.20, 0.30, 0.55)        # ciel bleu lumineux (reflet brillant)
	skymat.sky_horizon_color = Color(0.55, 0.35, 0.70)    # halo magenta clair
	skymat.ground_bottom_color = Color(0.06, 0.06, 0.09)
	skymat.ground_horizon_color = Color(0.30, 0.16, 0.42)
	skymat.sky_energy_multiplier = 1.8
	skymat.ground_energy_multiplier = 1.0
	var sky := Sky.new()
	sky.sky_material = skymat
	env.sky = sky
	env.background_mode = Environment.BG_COLOR   # fond = void noir (le sky ne sert QUE de reflet)
	env.background_color = Color(0, 0, 0)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR   # ambiant sombre = couloir pas lavé
	env.reflected_light_source = Environment.REFLECTION_SOURCE_SKY
	env.ambient_light_color = Color(0.10, 0.10, 0.13)
	env.ambient_light_energy = 1.0
	env.fog_enabled = true
	env.fog_light_color = Color(0, 0, 0)
	env.fog_density = 0.0
	# GLOW / BLOOM néon : seuls les éléments HDR (>1 : anneaux/arêtes/cadre/bille) halotent.
	env.glow_enabled = true
	env.glow_intensity = 0.65        # GLOW/BLOOM néon REMIS (le jeu en a besoin — David)
	env.glow_strength = 1.0
	env.glow_bloom = 0.08
	env.glow_blend_mode = Environment.GLOW_BLEND_MODE_SCREEN
	env.glow_hdr_threshold = 1.0
	for i in range(7):
		env.set_glow_level(i, 1.0 if (i >= 1 and i <= 4) else 0.0)   # halo néon large REMIS
	_env = env
	var we := WorldEnvironment.new()
	we.environment = env
	add_child(we)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-35, -25, 0)
	sun.light_energy = 0.9
	add_child(sun)

func _build_camera() -> void:
	cam = Camera3D.new()
	# FOV ÉLARGI : on rapproche la caméra (_camZ) pour garder ±HALF_H plein écran malgré le champ plus large.
	var fov_rad := 2.0 * atan(float(C.HALF_H) / C.FOCAL) * FOV_WIDEN
	_camZ = (float(C.HALF_H) * S) / tan(fov_rad / 2.0)
	cam.position = Vector3(0, 0, _camZ)
	cam.keep_aspect = Camera3D.KEEP_HEIGHT
	cam.fov = rad_to_deg(fov_rad)
	cam.near = 0.02
	cam.far = _camZ + (C.FOCAL + DRAW) * S * 1.5
	add_child(cam)

func _corridor_shader() -> Shader:
	var sh := Shader.new()
	sh.code = "shader_type spatial;\nrender_mode unshaded, cull_disabled;\nuniform vec3 theme : source_color = vec3(1.0);\nvoid fragment() { ALBEDO = COLOR.rgb * theme; }\n"
	return sh

func _build_corridor() -> void:
	_corridor_mat = ShaderMaterial.new()
	_corridor_mat.shader = _corridor_shader()
	_corridor = MeshInstance3D.new()
	_corridor.material_override = _corridor_mat
	add_child(_corridor)
	var hw := C.HALF_W * S
	var hh := C.HALF_H * S
	var depth := DRAW * S
	var ntl := Vector3(-hw, hh, 0); var ntr := Vector3(hw, hh, 0); var nbr := Vector3(hw, -hh, 0); var nbl := Vector3(-hw, -hh, 0)
	var ftl := Vector3(-hw, hh, -depth); var ftr := Vector3(hw, hh, -depth); var fbr := Vector3(hw, -hh, -depth); var fbl := Vector3(-hw, -hh, -depth)
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	_sq(st, ntl, ntr, ftr, ftl, 0.42, 0.10)
	_sq(st, nbr, nbl, fbl, fbr, 0.34, 0.08)
	_sq(st, nbl, ntl, ftl, fbl, 0.72, 0.16)
	_sq(st, ntr, nbr, fbr, ftr, 0.72, 0.16)
	_sq(st, ftl, ftr, fbr, fbl, 0.20, 0.20)
	_corridor.mesh = st.commit()

func _sq(st: SurfaceTool, a: Vector3, b: Vector3, c: Vector3, d: Vector3, kn: float, kf: float) -> void:
	var cn := Color(kn, kn, kn); var cf := Color(kf, kf, kf)
	st.set_color(cn); st.add_vertex(a); st.set_color(cn); st.add_vertex(b); st.set_color(cf); st.add_vertex(c)
	st.set_color(cn); st.add_vertex(a); st.set_color(cf); st.add_vertex(c); st.set_color(cf); st.add_vertex(d)

func _unshaded_vc(transparent: bool) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.vertex_color_use_as_albedo = true
	m.cull_mode = BaseMaterial3D.CULL_DISABLED
	if transparent:
		m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		m.depth_draw_mode = BaseMaterial3D.DEPTH_DRAW_DISABLED
	return m

func _build_dynamic() -> void:
	_fills = MeshInstance3D.new()
	_fills.material_override = _unshaded_vc(false)
	add_child(_fills)
	_lines = MeshInstance3D.new()
	_lines.material_override = _unshaded_vc(true)
	add_child(_lines)
	_shadowMesh = MeshInstance3D.new()
	_shadowMesh.material_override = _unshaded_vc(true)   # transparent → ombres douces, occultées par les murs
	add_child(_shadowMesh)
	# MESH ADDITIF (BLEND_ADD) : vrais glows néon qui AJOUTENT de la lumière (god-rays, wall-bounce, SSR, flash).
	_fxAdd = MeshInstance3D.new()
	var am := StandardMaterial3D.new()
	am.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	am.vertex_color_use_as_albedo = true
	am.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	am.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	am.cull_mode = BaseMaterial3D.CULL_DISABLED
	am.depth_draw_mode = BaseMaterial3D.DEPTH_DRAW_DISABLED
	_fxAdd.material_override = am
	add_child(_fxAdd)
	_aoMesh = MeshInstance3D.new()
	_aoMesh.material_override = _unshaded_vc(true)   # alpha transparent (assombrit les coins)
	add_child(_aoMesh)
	_specMesh = MeshInstance3D.new()
	var spm := StandardMaterial3D.new()
	spm.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	spm.vertex_color_use_as_albedo = true
	spm.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	spm.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	spm.cull_mode = BaseMaterial3D.CULL_DISABLED
	spm.no_depth_test = false   # depth-test : occultée par les obstacles devant (plus de bille « à travers »)
	spm.depth_draw_mode = BaseMaterial3D.DEPTH_DRAW_DISABLED
	_specMesh.material_override = spm
	add_child(_specMesh)
	# RAQUETTE-VITRE : pane de verre translucide teinté (transparence ALPHA, reflets/fresnel) DERRIÈRE
	# le cadre lumineux. no_depth_test → toujours visible ; l'alpha laisse voir le couloir au travers.
	_paddleGlass = MeshInstance3D.new()
	var gm := StandardMaterial3D.new()
	gm.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	gm.albedo_color = Color(0.45, 0.72, 1.0, 0.17)
	gm.metallic = 0.6
	gm.roughness = 0.06
	gm.rim_enabled = true
	gm.rim = 0.9
	gm.rim_tint = 0.2
	gm.emission_enabled = true
	gm.emission = Color(0.3, 0.6, 1.0)
	gm.emission_energy_multiplier = 0.10
	gm.cull_mode = BaseMaterial3D.CULL_DISABLED
	gm.no_depth_test = true
	gm.depth_draw_mode = BaseMaterial3D.DEPTH_DRAW_DISABLED
	_paddleGlass.material_override = gm
	add_child(_paddleGlass)
	# RAQUETTE : matériau UNSHADED + no_depth_test → dessinée TOUJOURS au-dessus (jamais masquée).
	_paddleMesh = MeshInstance3D.new()
	var pm := StandardMaterial3D.new()
	pm.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	pm.vertex_color_use_as_albedo = true
	pm.cull_mode = BaseMaterial3D.CULL_DISABLED
	pm.no_depth_test = true
	pm.depth_draw_mode = BaseMaterial3D.DEPTH_DRAW_DISABLED
	_paddleMesh.material_override = pm
	add_child(_paddleMesh)

func _build_ball() -> void:
	_ball = MeshInstance3D.new()
	var sm := SphereMesh.new()
	sm.radius = C.BALL_R * S
	sm.height = C.BALL_R * S * 2.0
	sm.radial_segments = 96     # haute résolution → sphère bien lisse (4k feel)
	sm.rings = 48
	_ball.mesh = sm
	_ballMeshNormal = sm
	# MESH DISCO : sphère BASSE RÉSO → facettes (boule à facettes de boîte de nuit) pour le passage disco.
	var dm := SphereMesh.new()
	dm.radius = C.BALL_R * S
	dm.height = C.BALL_R * S * 2.0
	dm.radial_segments = 16
	dm.rings = 9
	_ballMeshDisco = dm
	var mat := StandardMaterial3D.new()
	mat.albedo_color = Color(0.96, 0.97, 1.0)
	mat.metallic = 1.0          # chrome plein
	mat.metallic_specular = 1.0
	mat.roughness = 0.0         # MIROIR PARFAIT (boule de pétanque polie) — reflets nets, pas flous
	mat.rim_enabled = false        # contour propre comme une vraie boule miroir
	mat.emission_enabled = false   # pur miroir : aucune lueur qui salirait le reflet
	_ballMat = mat
	_ball.material_override = mat   # material_override → marche aussi après swap de mesh (disco)
	add_child(_ball)
	# SONDE DE RÉFLEXION qui suit la bille : capture le couloir néon autour d'elle → reflets chromés
	# réels (sinon le métal ne reflète que le fond noir = blob terne). interior = on est dans un tunnel.
	_refProbe = ReflectionProbe.new()
	_refProbe.update_mode = ReflectionProbe.UPDATE_ALWAYS
	_refProbe.interior = true
	_refProbe.box_projection = true
	_refProbe.intensity = 1.0
	_refProbe.size = Vector3(float(C.HALF_W) * 2.0 * S * 1.05, float(C.HALF_H) * 2.0 * S * 1.05, 20.0)
	add_child(_refProbe)

## « STAGE N » = BANDEROLE rendue en TEXTURE (SubViewport : bandeau sombre + label), sur un quad qui
## traverse le HAUT du couloir MUR À MUR au fond → jamais "en l'air" (touche les deux parois), in-world.
func _build_stage_banner() -> void:
	_stageVP = SubViewport.new()
	_stageVP.size = Vector2i(1024, 176)
	_stageVP.transparent_bg = true
	_stageVP.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	_stageLbl = Label.new()
	_stageLbl.text = "STAGE 1"
	var bold := FontVariation.new()                       # faux-BOLD (pas de fichier de police gras)
	bold.base_font = ThemeDB.fallback_font
	bold.variation_embolden = 0.7
	_stageLbl.add_theme_font_override("font", bold)
	_stageLbl.add_theme_font_size_override("font_size", 130)
	_stageLbl.add_theme_color_override("font_color", Color(1, 1, 1))   # BLANC, sans cadre
	_stageLbl.add_theme_constant_override("outline_size", 12)          # fin contour noir = lisibilité (pas un cadre)
	_stageLbl.add_theme_color_override("font_outline_color", Color(0, 0, 0))
	_stageLbl.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_stageLbl.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	_stageLbl.set_anchors_preset(Control.PRESET_FULL_RECT)
	_stageVP.add_child(_stageLbl)
	add_child(_stageVP)
	_stageMesh = MeshInstance3D.new()
	_stageMesh.mesh = QuadMesh.new()
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.albedo_texture = _stageVP.get_texture()
	mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	mat.billboard_mode = BaseMaterial3D.BILLBOARD_DISABLED   # PLAT, intégré au mur
	mat.no_depth_test = false                                # DEPTH-TESTÉ = vraiment peint sur le mur
	_stageMesh.material_override = mat
	_stageMesh.visible = false
	add_child(_stageMesh)

## « STAGE N » = texture peinte sur UN SEUL mur du stage (le premier mur rencontré en y entrant),
## intégrée (depth-testée, sur la face du mur). Pas sur chaque obstacle.
func _update_stage_banner() -> void:
	if _stageMesh == null:
		return
	var st := game.stage()
	# à l'entrée d'un nouveau stage : on fixe LE mur-marqueur = le 1er gate devant (une seule fois).
	if st != _markerStage:
		var nz: float = INF
		for g in game.gates:
			if g.get("bossWall") or g.get("cleared"):
				continue
			var gz: float = g["z"]
			if gz > game.playerZ + 30.0 and gz < nz:
				nz = gz
		if nz != INF:
			_markerStage = st
			_markerZ = nz
	var zr: float = _markerZ - game.playerZ
	var marker_alive := false
	for g in game.gates:
		if absf(float(g["z"]) - _markerZ) < 1.0:
			marker_alive = not g.get("cleared") and not g.get("bossWall")
			break
	if game.status == "playing" and marker_alive and _markerStage == st and zr > 8.0 and zr < DRAW * 0.95:
		_stageMesh.visible = true
		var want := "STAGE %d" % st
		if _stageLbl.text != want:
			_stageLbl.text = want
		var ww := 2.0 * float(C.HALF_W) * S * 0.78
		(_stageMesh.mesh as QuadMesh).size = Vector2(ww, ww * 176.0 / 1024.0)
		# sur la face AVANT du mur-marqueur (1 unité devant pour ne pas z-fighter), bande HAUTE (solide)
		_stageMesh.position = _p3(0.0, -float(C.HALF_H) * 0.74, zr - 1.0)
	else:
		_stageMesh.visible = false

## Texte « STAGE N » en relief sur le mur-bannière (fidélité Amiga : gros caractères biseautés).
func _build_banner() -> void:
	_banner = Label3D.new()
	_banner.billboard = BaseMaterial3D.BILLBOARD_DISABLED
	_banner.font_size = 110
	_banner.outline_size = 14
	_banner.modulate = Color(0.92, 0.92, 1.0)
	_banner.outline_modulate = Color(0.15, 0.15, 0.2)
	_banner.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_banner.pixel_size = S
	_banner.visible = false
	_banner.no_depth_test = false  # PLAQUÉ dans le monde 3D : occulté par les murs proches, recule avec
	                               # le couloir (avant : dessiné par-dessus tout → flottait « en l'air »)
	add_child(_banner)

## Place la bannière sur le mur "label" le plus proche devant le joueur (ou cache).
func _update_banner() -> void:
	var best = null
	var bz := INF
	for w in game.gates:
		if w.get("label") == null:
			continue
		var zr: float = w["z"] - game.playerZ
		if zr > 30.0 and zr < DRAW and zr < bz:
			bz = zr
			best = w
	if best == null:
		_banner.visible = false
		return
	_banner.visible = true
	_banner.text = String(best["label"])
	# sur le mur, en haut (y négatif = haut), légèrement devant le plan du mur
	_banner.position = _p3(0.0, -C.HALF_H * 0.45, bz - 2.0)

func _build_hud() -> void:
	var layer := CanvasLayer.new()
	add_child(layer)
	_hud = Hud3D.new()
	_hud.game = game
	layer.add_child(_hud)

# --------------------------------------------------------------- BOUCLE
func _process(dt: float) -> void:
	_gather_input(dt)
	if (game.status == "title" or game.status == "intro") and inp.launch:
		# tap dans la bande "MODE" (≈0.62–0.77 de la hauteur) = changer de mode ; ailleurs = jouer.
		var _vh := get_viewport().get_visible_rect().size.y
		if _touchMode and _dragFrom.y > _vh * 0.86 and _dragFrom.y < _vh * 0.97:
			game.endless = not game.endless
		else:
			inp.menuStart = 1
		inp.launch = false
	elif (game.status == "gameover" or game.status == "win") and inp.launch:
		inp.restart = true   # TAP = rejouer (pas de touche R sur iPhone)
		inp.launch = false
	game.step(dt, inp)
	if _forceBoostShot:
		game.boostFx = true
	audio.set_material(_decor_mat(_decor()))   # SFX PAR AMBIANCE : timbre des rebonds selon le décor
	for ev in game.events:
		audio.play_event(ev)
		_react_event(ev)                       # particules + shake + squash selon l'event
	if game.status != _prevStatus:
		audio.set_music_mode(game.status)  # musique titre uniquement
		_prevStatus = game.status
	# GLOW coupé sur la PAGE TITRE (texte + artwork NETS, plus de bloom qui bave) ; plein dans le jeu.
	if _env != null:
		_env.glow_enabled = not (game.status == "title" or game.status == "intro")
	_update_particles(dt)
	# Boost : FOV total >= 120°. On rapproche la caméra à chaque frame pour garder le tunnel plein cadre,
	# donc pas de bords noirs malgré le grand angle.
	var basefov := rad_to_deg(2.0 * atan(float(C.HALF_H) / C.FOCAL) * FOV_WIDEN)
	var boostTarget := maxf(BOOST_FOV_DEG - basefov, 0.0) if game.boostFx else 0.0
	_boostFov += (boostTarget - _boostFov) * (1.0 - exp(-dt * 6.0))   # lerp exponentiel (frame-rate safe)
	# CAMÉRA : punch de FOV au hit-stop (franc) + boost (doux) + screen-shake.
	var activeFov := clampf(basefov + game.hitStopT * 90.0 + _boostFov, 45.0, 128.0)
	cam.fov = activeFov
	var camZNow := (float(C.HALF_H) * S) / tan(deg_to_rad(activeFov) * 0.5)
	cam.rotation = Vector3.ZERO   # vue de JEU = regard -Z (annule la rotation de la vue titre)
	_shakeT = maxf(0.0, _shakeT - dt)
	_flashT = maxf(0.0, _flashT - dt)
	_loseFlashT = maxf(0.0, _loseFlashT - dt)
	if _shakeT > 0.0:
		cam.position = Vector3(randf_range(-1.0, 1.0) * _shakeT * 0.25, randf_range(-1.0, 1.0) * _shakeT * 0.25, camZNow)
	else:
		cam.position = Vector3(0, 0, camZNow)   # CAMÉRA FIXE au centre (écran stable, app iOS portrait)
	_hud.demo = demo
	# FOND : FIXE sur le titre (figé) ; void coloré qui cycle en jeu.
	if _env != null:
		if game.status == "title" or game.status == "intro":
			_env.background_color = Color(0.02, 0.02, 0.05)
			_env.ambient_light_color = Color(0.12, 0.13, 0.18)
		else:
			var bh := fmod(float(maxi(1, game.stage()) - 1) * 0.137 + 0.58 + game.time * 0.10, 1.0)
			_env.background_color = Color.from_hsv(bh, 0.55, 0.06)
			_env.ambient_light_color = Color.from_hsv(bh, 0.35, 0.13)
	_update_ball()
	_build_world()
	_draw_shadows()
	_draw_specular()
	_update_paddle3d()
	_update_stage_banner()
	# ÉCRAN TITRE : vue à l'épaule d'une grosse bille (APRÈS _update_ball qui sinon la cacherait au titre).
	if (game.status == "title" or game.status == "intro") and not demo:
		_title_view(dt)
	if _ballMat != null and _ball != null and _ball.visible:
		_apply_ball_theme()
	if _ballcam and _ball != null and cam != null:   # gros plan d'inspection : bille DANS le couloir
		cam.position = Vector3(0.0, 0.0, 2.2)
		_ball.scale = Vector3.ONE * 3.5
		_ball.position = Vector3(0.0, 0.0, -2.2)
		_ball.visible = true
		if _refProbe != null:
			_refProbe.global_position = _ball.global_position

func _theme() -> Color:
	var d := _decor()
	var h: float
	if d.get("rainbow"):
		h = fmod(float(d.get("baseHue", d.get("hue", 0.58))) + game.time * float(d.get("hueSpeed", 0.0)), 1.0)
	else:
		h = float(d.get("hue", d.get("baseHue", 0.58)))
	return Color.from_hsv(h, float(d.get("sat", 0.62)), 0.95)
func _theme_v3() -> Vector3:
	var c := _theme()
	return Vector3(c.r, c.g, c.b)
func _accent() -> Color:
	var blok: int = (maxi(1, game.stage()) - 1) / 4
	return Color.from_hsv(fmod(float(blok) * 0.137 + 0.58, 1.0), 0.45, 1.0)

func _p3(x: float, y: float, zr: float) -> Vector3:
	return Vector3(x * S, -y * S, -zr * S)
func _fade(zr: float) -> float:
	var t := clampf(1.0 - zr / DRAW, 0.0, 1.0)
	return t * t

# accumulateurs (au lieu d'immediate-mode direct → on émet seulement si non vide, pas d'erreur surface)
func _fq(a: Vector3, b: Vector3, c: Vector3, d: Vector3, col: Color) -> void:
	_fv.append(a); _fc.append(col); _fv.append(b); _fc.append(col); _fv.append(c); _fc.append(col)
	_fv.append(a); _fc.append(col); _fv.append(c); _fc.append(col); _fv.append(d); _fc.append(col)
func _loop(pts: Array, col: Color) -> void:
	for i in range(pts.size()):
		_lv.append(pts[i]); _lc.append(col); _lv.append(pts[(i + 1) % pts.size()]); _lc.append(col)
func _seg(a: Vector3, b: Vector3, col: Color) -> void:
	_lv.append(a); _lc.append(col); _lv.append(b); _lc.append(col)
func _fxq(a: Vector3, b: Vector3, c: Vector3, d: Vector3, col: Color) -> void:   # quad ADDITIF
	_xv.append(a); _xc.append(col); _xv.append(b); _xc.append(col); _xv.append(c); _xc.append(col)
	_xv.append(a); _xc.append(col); _xv.append(c); _xc.append(col); _xv.append(d); _xc.append(col)
func _fxtri(a: Vector3, b: Vector3, c: Vector3, ca: Color, cb: Color, cc: Color) -> void:   # triangle ADDITIF dégradé
	_xv.append(a); _xc.append(ca); _xv.append(b); _xc.append(cb); _xv.append(c); _xc.append(cc)
func _aotri(a: Vector3, b: Vector3, c: Vector3, ca: Color, cb: Color, cc: Color) -> void:   # triangle SOMBRE dégradé (AO)
	_av.append(a); _ac.append(ca); _av.append(b); _ac.append(cb); _av.append(c); _ac.append(cc)
func _frame(x: float, y: float, hw: float, hh: float, zr: float, col: Color) -> void:
	_loop([_p3(x - hw, y - hh, zr), _p3(x + hw, y - hh, zr), _p3(x + hw, y + hh, zr), _p3(x - hw, y + hh, zr)], col)

func _draw_specular() -> void:
	# SPÉCULAIRE : point chaud brillant qui glisse à la surface de la bille chrome (highlight 3D mobile).
	if _specMesh == null:
		return
	if game.status == "title" or game.status == "intro" or game.balls.is_empty():
		_specMesh.mesh = null
		return
	var b = game.balls[0]
	var zr: float = b.z - game.playerZ
	if zr <= 0.0 or zr > DRAW:
		_specMesh.mesh = null
		return
	var r := float(C.BALL_R)
	var gx: float = b.x + sin(game.time * 1.3) * r * 0.32
	var gy: float = b.y - r * 0.4
	var gzr := zr - r * 1.15
	var sr := r * 0.42
	var c := Color(2.6, 2.8, 3.2, 0.95)
	var ce := Color(2.6, 2.8, 3.2, 0.0)
	var ctr := _p3(gx, gy, gzr)
	var im := ImmediateMesh.new()
	im.surface_begin(Mesh.PRIMITIVE_TRIANGLES)
	for i in range(10):
		var a0 := TAU * float(i) / 10.0
		var a1 := TAU * float(i + 1) / 10.0
		im.surface_set_color(c); im.surface_add_vertex(ctr)
		im.surface_set_color(ce); im.surface_add_vertex(_p3(gx + sr * cos(a0), gy + sr * sin(a0), gzr))
		im.surface_set_color(ce); im.surface_add_vertex(_p3(gx + sr * cos(a1), gy + sr * sin(a1), gzr))
	im.surface_end()
	_specMesh.mesh = im

## OMBRES DE CONTACT : blobs sombres dégradés sur le SOL, sous la balle et les obstacles → grounding 3D.
func _draw_shadows() -> void:
	if _shadowMesh == null:
		return
	if game.status == "title" or game.status == "intro" or game.balls.is_empty():
		_shadowMesh.mesh = null
		return
	var HH := float(C.HALF_H)
	var verts: Array = []
	for b in game.balls:
		_collect_blob(verts, b.x, maxf(0.0, b.z - game.playerZ), b.y, HH, C.BALL_R * 1.15)
	for o in game.obstacles:
		if o.get("broken") or o.get("electric") or o.get("boss") != null or o.get("kind") == "brick":
			continue
		var oz: float = o["z"] - game.playerZ
		if oz < 20.0 or oz > 2400.0:
			continue
		_collect_blob(verts, float(o["x"]), oz, float(o["y"]) + float(o["h"]) * 0.5, HH, float(o["w"]) * 0.45)
	for b in game.balls:   # REFLET MIROIR de la bille au sol
		_collect_reflection(verts, b.x, maxf(0.0, b.z - game.playerZ), b.y, HH, float(C.BALL_R) * 1.05)
	# REFLET NÉON de la bille sur le sol (effet 3D : la bille éclaire le sol au contact)
	var neon: Color = _decor().get("neon", Color(0.7, 0.9, 1.0))
	for b in game.balls:
		_collect_glow(verts, b.x, maxf(0.0, b.z - game.playerZ), b.y, HH, float(C.BALL_R), neon)
	if verts.is_empty():
		_shadowMesh.mesh = null
		return
	var im := ImmediateMesh.new()
	im.surface_begin(Mesh.PRIMITIVE_TRIANGLES)
	for v in verts:
		im.surface_set_color(v[1])
		im.surface_add_vertex(v[0])
	im.surface_end()
	_shadowMesh.mesh = im

## Un blob d'ombre (décagone dégradé centre opaque → bord transparent) sur le sol en (x, zr), assombri et
## RÉTRÉCI quand l'objet est près du sol, plus grand et plus pâle quand il est haut → vraie ombre de contact.
func _ao_corners(za: float, zb: float, HW: float, HH: float) -> void:
	# OCCLUSION AMBIANTE : crevasses sombres juste EN RETRAIT des arêtes sol/plafond (le rim reste au bord).
	var fm := (_fade(za) + _fade(zb)) * 0.5
	if fm < 0.06:
		return
	var aow := 70.0
	var ai := 14.0
	var dk := Color(0.0, 0.0, 0.0, 0.26 * fm)
	var tr := Color(0.0, 0.0, 0.0, 0.0)
	var yf := HH - 0.8
	var yc := -HH + 0.8
	_aotri(_p3(-HW + ai, yf, za), _p3(-HW + ai, yf, zb), _p3(-HW + ai + aow, yf, zb), dk, dk, tr); _aotri(_p3(-HW + ai, yf, za), _p3(-HW + ai + aow, yf, zb), _p3(-HW + ai + aow, yf, za), dk, tr, tr)
	_aotri(_p3(HW - ai, yf, za), _p3(HW - ai, yf, zb), _p3(HW - ai - aow, yf, zb), dk, dk, tr); _aotri(_p3(HW - ai, yf, za), _p3(HW - ai - aow, yf, zb), _p3(HW - ai - aow, yf, za), dk, tr, tr)
	_aotri(_p3(-HW + ai, yc, za), _p3(-HW + ai, yc, zb), _p3(-HW + ai + aow, yc, zb), dk, dk, tr); _aotri(_p3(-HW + ai, yc, za), _p3(-HW + ai + aow, yc, zb), _p3(-HW + ai + aow, yc, za), dk, tr, tr)
	_aotri(_p3(HW - ai, yc, za), _p3(HW - ai, yc, zb), _p3(HW - ai - aow, yc, zb), dk, dk, tr); _aotri(_p3(HW - ai, yc, za), _p3(HW - ai - aow, yc, zb), _p3(HW - ai - aow, yc, za), dk, tr, tr)

func _rim_light_segs(za: float, zb: float, HW: float, HH: float, d: Dictionary) -> void:
	# RIM-LIGHT : fines bandes néon HDR le long des arêtes sol/plafond → les bords du couloir captent la lumière (relief 3D).
	var fm := (_fade(za) + _fade(zb)) * 0.5
	if fm < 0.05:
		return
	var nn: Color = d["neon"]
	var c := Color(nn.r * 0.6, nn.g * 0.6, nn.b * 0.6)
	var th := 8.0
	var yf := HH - 1.5
	var yc := -HH + 1.5
	_fq(_p3(-HW, yf, za), _p3(-HW, yf, zb), _p3(-HW + th, yf, zb), _p3(-HW + th, yf, za), c)
	_fq(_p3(HW - th, yf, za), _p3(HW - th, yf, zb), _p3(HW, yf, zb), _p3(HW, yf, za), c)
	_fq(_p3(-HW, yc, za), _p3(-HW, yc, zb), _p3(-HW + th, yc, zb), _p3(-HW + th, yc, za), c)
	_fq(_p3(HW - th, yc, za), _p3(HW - th, yc, zb), _p3(HW, yc, zb), _p3(HW, yc, za), c)

func _collect_reflection(verts: Array, x: float, zr: float, by: float, HH: float, baseR: float) -> void:
	# REFLET MIROIR de la bille chrome sur le sol brillant : ellipse claire ÉCRASÉE sous la bille, fond avec la hauteur.
	var hf := clampf((HH - by) / (2.0 * HH), 0.0, 1.0)
	var a := 0.22 * (1.0 - hf) * clampf(_fade(zr) * 2.2, 0.0, 1.0)
	if a < 0.02:
		return
	var fy := HH - 3.3
	var sx := 1.0 - 0.5 * hf
	var r := baseR * (0.85 + 0.3 * (1.0 - hf))
	var col := Color(0.85, 0.92, 1.05, a)
	var edge := Color(0.85, 0.92, 1.05, 0.0)
	var ctr := _p3(x, fy, zr)
	var n := 18
	for i in range(n):
		var a0 := TAU * float(i) / float(n)
		var a1 := TAU * float(i + 1) / float(n)
		verts.append([ctr, col])
		verts.append([_p3(x + r * cos(a0) * sx, fy, zr + r * sin(a0) * 1.3), edge])
		verts.append([_p3(x + r * cos(a1) * sx, fy, zr + r * sin(a1) * 1.3), edge])

func _collect_blob(verts: Array, x: float, zr: float, oy: float, HH: float, baseR: float) -> void:
	# OMBRE DE CONTACT ronde + douce (pénombre 2 anneaux) sur le sol. Plus l'objet est HAUT (loin du sol),
	# plus l'ombre est GRANDE, PÂLE et décalée (lumière haut-avant) → ancrage 3D. Au sol : serrée et dense.
	var hf := clampf((HH - oy) / (2.0 * HH), 0.0, 1.0)
	var r := baseR * (0.95 + 1.35 * hf)
	var a := 0.6 * (1.0 - 0.5 * hf) * clampf(_fade(zr) * 2.2, 0.0, 1.0)
	if a < 0.03:
		return
	var fy := HH - 3.0
	var ox := x + 5.0 * hf
	var oz := zr + 8.0 + 22.0 * hf
	var zst := 1.30 + 0.45 * hf
	var ri := r * 0.5
	var core := Color(0.0, 0.0, 0.0, a)
	var mid := Color(0.0, 0.0, 0.0, a * 0.8)
	var edge := Color(0.0, 0.0, 0.0, 0.0)
	var ctr := _p3(ox, fy, oz)
	var n := 22
	for i in range(n):
		var a0 := TAU * float(i) / float(n)
		var a1 := TAU * float(i + 1) / float(n)
		var i0 := _p3(ox + ri * cos(a0), fy, oz + ri * sin(a0) * zst)
		var i1 := _p3(ox + ri * cos(a1), fy, oz + ri * sin(a1) * zst)
		var o0 := _p3(ox + r * cos(a0), fy, oz + r * sin(a0) * zst)
		var o1 := _p3(ox + r * cos(a1), fy, oz + r * sin(a1) * zst)
		verts.append([ctr, core]); verts.append([i0, mid]); verts.append([i1, mid])
		verts.append([i0, mid]); verts.append([o0, edge]); verts.append([o1, edge])
		verts.append([i0, mid]); verts.append([o1, edge]); verts.append([i1, mid])

func _wall_blob(wx: float, wy: float, zr: float, k: float, col: Color, side: int) -> void:
	# WALL-BOUNCE : glow ADDITIF radial sur la paroi (x ou y fixe) au point que la bille frôle.
	var a := 0.55 * k
	if a < 0.03:
		return
	var r := float(C.BALL_R) * (2.0 + 3.2 * k)
	var ctr := _p3(wx, wy, zr)
	var c0 := Color(col.r, col.g, col.b, a)
	var ce := Color(col.r, col.g, col.b, 0.0)
	for i in range(14):
		var a0 := TAU * float(i) / 14.0
		var a1 := TAU * float(i + 1) / 14.0
		var p0: Vector3
		var p1: Vector3
		if side <= 1:
			p0 = _p3(wx, wy + r * cos(a0), zr + r * sin(a0))
			p1 = _p3(wx, wy + r * cos(a1), zr + r * sin(a1))
		else:
			p0 = _p3(wx + r * cos(a0), wy, zr + r * sin(a0))
			p1 = _p3(wx + r * cos(a1), wy, zr + r * sin(a1))
		_fxtri(ctr, p0, p1, c0, ce, ce)
func _collect_glow(verts: Array, x: float, zr: float, oy: float, HH: float, baseR: float, col: Color) -> void:
	# halo coloré (couleur néon du thème) sur le sol, FORT au contact (bille au sol), nul en hauteur.
	var hf := clampf((HH - oy) / (2.0 * HH), 0.0, 1.0)
	var a := 0.4 * (1.0 - hf) * clampf(_fade(zr) * 2.2, 0.0, 1.0)
	if a < 0.03:
		return
	var fy := HH - 3.6
	var r := baseR * (0.85 + 0.5 * hf)
	var core := Color(col.r, col.g, col.b, a)
	var edge := Color(col.r, col.g, col.b, 0.0)
	var ctr := _p3(x, fy, zr)
	var n := 18
	for i in range(n):
		var a0 := TAU * float(i) / float(n)
		var a1 := TAU * float(i + 1) / float(n)
		verts.append([ctr, core])
		verts.append([_p3(x + r * cos(a0), fy, zr + r * sin(a0) * 1.3), edge])
		verts.append([_p3(x + r * cos(a1), fy, zr + r * sin(a1) * 1.3), edge])

func _build_world() -> void:
	_fv.clear(); _fc.clear(); _lv.clear(); _lc.clear()
	_xv.clear(); _xc.clear()
	_av.clear(); _ac.clear()
	var theme := _theme()
	var pZ: float = game.playerZ
	var hw := float(C.HALF_W)
	var hh := float(C.HALF_H)

	# DÉCOR selon le passage thémé (varie : disco/glace/casino/inferno/tempête/void/normal)
	var d := _decor()
	_walls_segmented(pZ, hw, hh, d)

	# (ancien carré d'ombre retiré — ombre RONDE douce gérée par _draw_shadows/_collect_blob)

	# anneaux + arêtes NÉON (HDR → halotent), couleur du THÈME courant
	var nn: Color = d["neon"]
	var z := RING_SPACING - fmod(pZ, RING_SPACING)
	while z < DRAW:
		if z >= 1.0:
			var a := clampf((DRAW - z) / (DRAW * 0.42), 0.0, 1.0) * 0.9
			a *= clampf((z - 260.0) / 650.0, 0.0, 1.0)   # FADE les anneaux PROCHES → plus de cadre blanc au bord de l'écran
			if a > 0.01:
				_loop([_p3(-hw, -hh, z), _p3(hw, -hh, z), _p3(hw, hh, z), _p3(-hw, hh, z)], Color(nn.r, nn.g, nn.b, a))
		z += RING_SPACING
	var ec := Color(nn.r, nn.g, nn.b, 0.55)
	for cr in [[-hw, -hh], [hw, -hh], [hw, hh], [-hw, hh]]:
		_seg(_p3(cr[0], cr[1], 300.0), _p3(cr[0], cr[1], DRAW), ec)   # arêtes démarrent PLUS LOIN (pas de coin blanc proche)

	for w in game.gates:
		var gzr: float = w["z"] - pZ
		if gzr < -40.0 or gzr > DRAW:
			continue
		# cleared = validé pour l'avancement, pas supprimé du décor : le mur reste fixe/visible
		# jusqu'à ce que la caméra l'ait réellement dépassé.
		_gate3d(w, maxf(gzr, 0.0), theme)

	for o in game.obstacles:
		var ozr: float = o["z"] - pZ
		if ozr < -OBSTACLE_NEAR_KEEP_Z or ozr > DRAW:
			continue
		var obstacle_broken: bool = o.get("broken")
		var obstacle_active := Level.obstacle_active(o, game.time)
		var ctr := {"x": game.paddle.x, "y": o["y"]} if o.get("track") else Level.obstacle_center(o, game.time)
		_obstacle3d(o, ctr, ozr, d, obstacle_active, obstacle_broken)

	for pw in game.powerups:
		if pw.get("taken"):
			continue
		var wzr: float = pw["z"] - pZ
		if wzr < 0.0 or wzr > DRAW:
			continue
		_powerup3d(pw, wzr)

	for m in game.magnets:
		var mzr: float = m["z"] - pZ
		if mzr < 0.0 or mzr > DRAW:
			continue
		_magnet3d(m, mzr)

	# (la RAQUETTE est dans un mesh DÉDIÉ no_depth_test → toujours ENTIÈREMENT visible, cf _update_paddle3d)
	if game.enemyActive:
		var ezr: float = game.enemyZ - pZ
		if ezr > 0.0 and ezr < DRAW:
			_frame(game.enemy.x, game.enemy.y, game.enemy.eff_hw(), game.enemy.eff_hh(), ezr, Color(3.2, 0.6, 0.4, 0.95))   # ennemi NÉON rouge

	# ACCÉLÉRATION : traînées lumineuses qui FILENT sur les côtés/sol vers la caméra (centre
	# DÉGAGÉ, on voit le couloir) → vraie sensation de vitesse 3D. + coup de FOV (cf _process).
	if game.boostFx:
		for bi in range(36):
			var sd := float(bi) * 0.61803398
			var side := bi % 3                                   # 0=gauche 1=droite 2=sol ; plafond retiré
			var along := fmod(sd * 7.13, 1.0) * 2.0 - 1.0        # position le long de la paroi (-1..1)
			var zc := DRAW * (1.0 - fmod(sd + game.time * 2.6, 1.0))   # défile vers la caméra
			var ln := DRAW * (0.07 + 0.07 * fmod(sd * 3.7, 1.0))  # longueur de la traînée
			var ax := 0.0; var ay := 0.0; var bx := 0.0; var by := 0.0
			match side:
				0: ax = -hw; ay = along * hh; bx = -hw; by = along * hh
				1: ax = hw; ay = along * hh; bx = hw; by = along * hh
				_: ax = along * hw; ay = hh; bx = along * hw; by = hh
			var fade := clampf(1.0 - zc / DRAW, 0.0, 1.0)        # plus vif en se rapprochant
			var bc: Color = d["neon"]
			var c := Color(bc.r * 0.55, bc.g * 0.55, bc.b * 0.55, 0.12 + 0.32 * fade)
			_seg(_p3(ax, ay, zc), _p3(bx, by, zc + ln), c)

	# POUSSIÈRE DE PROFONDEUR (starfield/parallax) : fins traits qui DÉFILENT dans le volume → profondeur 3D
	for di in range(40):
		var sd := float(di) * 0.61803398
		var dx := (fmod(sd * 5.73, 1.0) * 2.0 - 1.0) * hw * 0.92
		var dy := (fmod(sd * 9.31, 1.0) * 2.0 - 1.0) * hh * 0.92
		var dz := DRAW * (1.0 - fmod(sd + game.time * 0.45, 1.0))
		var dl := 12.0 + 26.0 * fmod(sd * 3.13, 1.0)
		var dfade := clampf(1.0 - dz / DRAW, 0.0, 1.0)
		_seg(_p3(dx, dy, dz), _p3(dx, dy, dz + dl), Color(0.65, 0.8, 1.1, 0.08 + 0.2 * dfade))

	# ANNEAUX DE CHOC : cercles néon qui jaillissent des impacts (rebonds, casses) puis s'évanouissent
	var _alive: Array = []
	for sh in _shocks:
		var age: float = game.time - float(sh["t0"])
		if age < 0.0 or age > 0.45:
			continue
		_alive.append(sh)
		var szr: float = float(sh["z"]) - pZ
		if szr < 0.0 or szr > DRAW:
			continue
		var rad: float = 18.0 + age * 650.0
		var k: float = 1.0 - age / 0.45
		var sc: Color = sh["col"]
		var ring: Array = []
		for ri in range(20):
			var ang := TAU * float(ri) / 20.0
			ring.append(_p3(float(sh["x"]) + rad * cos(ang), float(sh["y"]) + rad * sin(ang), szr))
		_loop(ring, Color(sc.r, sc.g, sc.b, k * 0.5))
	_shocks = _alive

	# HALO VOLUMÉTRIQUE de la bille : rayons néon tournants autour, + longs/intenses à grande vitesse / boost
	if not game.balls.is_empty():
		var hb = game.balls[0]
		var hzr: float = hb.z - pZ
		if hzr > 0.0 and hzr < DRAW:
			var spd: float = sqrt(hb.vx * hb.vx + hb.vy * hb.vy + hb.vz * hb.vz)
			var ksp: float = clampf(spd / float(C.MAX_VZ), 0.2, 1.0)
			var hr: float = float(C.BALL_R) * (1.4 + 1.2 * ksp)
			var hcol := _theme()
			for hi in range(8):
				var ang2 := TAU * float(hi) / 8.0 + game.time * 1.5
				var r0 := float(C.BALL_R) * 1.2
				_seg(_p3(hb.x + r0 * cos(ang2), hb.y + r0 * sin(ang2), hzr), _p3(hb.x + hr * cos(ang2), hb.y + hr * sin(ang2), hzr), Color(hcol.r * 2.0, hcol.g * 2.2, hcol.b * 2.6, 0.16 * ksp))

	# RÉTICULE D'ARRIVÉE : la bille revient (vz<0) → on prédit son point d'impact au plan raquette et on
	# dessine un anneau+croix au sol qui S'INTENSIFIE à l'approche. Indispensable sans aide à la visée :
	# le joueur sait où se placer pour le rattrapage. (Extrapolation simple, ignore spin/aimants = cosmétique.)
	if not game.balls.is_empty():
		var rb = game.balls[0]
		if not rb.stuck and rb.vz < -1.0 and rb.z > pZ + 20.0:
			var t_hit: float = (rb.z - pZ) / maxf(1.0, -rb.vz)
			if t_hit < 2.5:   # seulement si l'arrivée est proche (sinon le réticule est inutile/bruyant)
				var lx: float = clampf(rb.x + rb.vx * t_hit, -hw, hw)
				var ly: float = clampf(rb.y + rb.vy * t_hit, -hh, hh)
				var prox: float = clampf(1.0 - t_hit / 2.5, 0.0, 1.0)   # 0 loin → 1 au contact
				var pulse: float = 0.6 + 0.4 * sin(game.time * 10.0)
				var rc: Color = _theme()
				var a: float = (0.25 + 0.55 * prox) * pulse
				var ringR: float = float(C.BALL_R) * (2.2 + 1.5 * (1.0 - prox))   # se resserre à l'approche
				var ring: Array = []
				for ri in range(20):
					var ang := TAU * float(ri) / 20.0
					ring.append(_p3(lx + ringR * cos(ang), ly + ringR * sin(ang), 0.5))
				_loop(ring, Color(rc.r * 2.0, rc.g * 2.2, rc.b * 2.6, a))
				# croix au centre du réticule
				var cr: float = float(C.BALL_R) * 1.4
				_seg(_p3(lx - cr, ly, 0.5), _p3(lx + cr, ly, 0.5), Color(rc.r * 2.0, rc.g * 2.2, rc.b * 2.6, a * 0.8))
				_seg(_p3(lx, ly - cr, 0.5), _p3(lx, ly + cr, 0.5), Color(rc.r * 2.0, rc.g * 2.2, rc.b * 2.6, a * 0.8))

	# WALL-BOUNCE LIGHT : la bille ILLUMINE les parois qu'elle frôle (glow néon additif)
	if not game.balls.is_empty():
		var wb = game.balls[0]
		var wzr2: float = wb.z - pZ
		if wzr2 > 5.0 and wzr2 < DRAW:
			var gcol: Color = _theme()
			gcol = Color(gcol.r * 1.8, gcol.g * 2.0, gcol.b * 2.5)
			var near := 175.0
			if hw + wb.x < near: _wall_blob(-hw, wb.y, wzr2, 1.0 - (hw + wb.x) / near, gcol, 0)
			if hw - wb.x < near: _wall_blob(hw, wb.y, wzr2, 1.0 - (hw - wb.x) / near, gcol, 1)
			if hh - wb.y < near: _wall_blob(wb.x, hh, wzr2, 1.0 - (hh - wb.y) / near, gcol, 2)
			if hh + wb.y < near: _wall_blob(wb.x, -hh, wzr2, 1.0 - (hh + wb.y) / near, gcol, 3)

	# GOD-RAYS : faisceaux néon qui rayonnent de l'ouverture du gate le plus proche vers la caméra
	var grg = null
	var grz := INF
	for g in game.gates:
		if g.get("cleared") or g.get("bossWall") or g.get("brickWall") != null or g.get("kind") == "multi":
			continue
		var gz: float = g["z"] - pZ
		if gz > 80.0 and gz < grz and gz < DRAW * 0.65:
			grz = gz; grg = g
	if grg != null:
		var gap := Level.gate_gap(grg, game.time)
		var gx: float = gap["x"]; var gy: float = gap["y"]
		var grr: float = maxf(float(gap["hw"]), float(gap["hh"])) * 0.5
		var nn3: Color = _decor()["neon"]
		var grf: float = _fade(grz) * 0.22
		var src := Color(nn3.r * 0.5, nn3.g * 0.55, nn3.b * 0.65, grf)
		var tip := Color(nn3.r * 0.5, nn3.g * 0.55, nn3.b * 0.65, 0.0)
		var nearZ: float = maxf(3.0, grz * 0.22)
		for i in range(12):
			var ang := TAU * float(i) / 12.0 + game.time * 0.25
			var r1 := grr
			var r2 := grr * 2.0
			var w := 9.0
			var px := -sin(ang) * w; var py := cos(ang) * w
			var ax := gx + cos(ang) * r1; var ay := gy + sin(ang) * r1
			var bx := gx + cos(ang) * r2; var by := gy + sin(ang) * r2
			_fxtri(_p3(ax + px, ay + py, grz), _p3(ax - px, ay - py, grz), _p3(bx, by, nearZ), src, src, tip)

	# SSR : strie de reflet vertical (« sol mouillé ») sous la bille, étirée vers la caméra, additive
	if not game.balls.is_empty():
		var sb = game.balls[0]
		var sbzr: float = sb.z - pZ
		if sbzr > 30.0 and sbzr < DRAW:
			var shf: float = clampf((hh - sb.y) / (2.0 * hh), 0.0, 1.0)
			var sal: float = 0.3 * (1.0 - shf) * _fade(sbzr)
			if sal > 0.02:
				var ssw := float(C.BALL_R) * 0.7
				var stc: Color = _theme()
				var sc0 := Color(stc.r * 1.6, stc.g * 1.8, stc.b * 2.2, sal)
				var sc1 := Color(stc.r * 1.6, stc.g * 1.8, stc.b * 2.2, 0.0)
				var slen := float(C.BALL_R) * (3.0 + 4.0 * (1.0 - shf))
				var sy0 := hh - 0.6
				_fxtri(_p3(sb.x - ssw, sy0, sbzr), _p3(sb.x + ssw, sy0, sbzr), _p3(sb.x + ssw * 0.4, sy0, sbzr - slen), sc0, sc0, sc1)
				_fxtri(_p3(sb.x - ssw, sy0, sbzr), _p3(sb.x + ssw * 0.4, sy0, sbzr - slen), _p3(sb.x - ssw * 0.4, sy0, sbzr - slen), sc0, sc1, sc1)

	# FLASH d'impact (gros chocs) : bref éclair additif plein cadre près de la caméra
	if _flashT > 0.0:
		var fk: float = clampf(_flashT / 0.16, 0.0, 1.0)
		_fxq(_p3(-hw, -hh, 2.5), _p3(hw, -hh, 2.5), _p3(hw, hh, 2.5), _p3(-hw, hh, 2.5), Color(0.45, 0.55, 0.8, 0.28 * fk))
	# FLASH ROUGE de perte de vie : plein cadre saturé rouge (distinct du flash blanc d'impact)
	if _loseFlashT > 0.0:
		var lk: float = clampf(_loseFlashT / 0.30, 0.0, 1.0)
		_fxq(_p3(-hw, -hh, 2.5), _p3(hw, -hh, 2.5), _p3(hw, hh, 2.5), _p3(-hw, hh, 2.5), Color(2.4, 0.15, 0.2, 0.45 * lk))

	# TRAIL coloré de la bille (segments HDR qui s'estompent)
	if _trail.size() >= 2:
		var tcol := Color.from_hsv(fmod(float(maxi(1, game.stage()) - 1) * 0.137 + 0.58 + game.time * 0.1, 1.0), 0.8, 1.0)
		for ti in range(_trail.size() - 1):
			var f := float(ti) / float(_trail.size())
			var tza: float = _trail[ti].z - pZ
			var tzb: float = _trail[ti + 1].z - pZ
			if tza > 0.0 and tzb > 0.0 and tza < DRAW:
				_seg(_p3(_trail[ti].x, _trail[ti].y, tza), _p3(_trail[ti + 1].x, _trail[ti + 1].y, tzb), Color(tcol.r * 2.2 * f, tcol.g * 2.2 * f, tcol.b * 2.2 * f, f))

	# PARTICULES : étincelles filaires, pas de quads carrés qui pixelisent au rebond.
	for p in _particles:
		var pzr: float = p["p"].z - pZ
		if pzr > 5.0 and pzr < DRAW:
			var pf: float = clampf(p["life"] / 0.6, 0.0, 1.0)
			var pc: Color = p["col"]
			var px: float = p["p"].x
			var py: float = p["p"].y
			var vel: Vector3 = p["v"]
			var trail := vel.normalized() * clampf(vel.length() * 0.035, 10.0, 34.0)
			var hot := Color(pc.r * 2.8, pc.g * 2.8, pc.b * 2.8, 0.72 * pf)
			var dim := Color(pc.r * 1.4, pc.g * 1.4, pc.b * 1.4, 0.0)
			_seg(_p3(px, py, pzr), _p3(px - trail.x, py - trail.y, pzr - trail.z), hot)
			var s := 2.5 + 4.5 * pf
			_fxtri(_p3(px - s, py, pzr), _p3(px + s, py, pzr), _p3(px, py - s * 0.55, pzr), hot, hot, dim)

	# émission : seulement si non vide (sinon ImmediateMesh.surface_end() erreur)
	var imf := ImmediateMesh.new()
	if _fv.size() > 0:
		imf.surface_begin(Mesh.PRIMITIVE_TRIANGLES)
		for i in range(_fv.size()):
			imf.surface_set_color(_fc[i]); imf.surface_add_vertex(_fv[i])
		imf.surface_end()
	_fills.mesh = imf
	var iml := ImmediateMesh.new()
	if _lv.size() > 0:
		iml.surface_begin(Mesh.PRIMITIVE_LINES)
		for i in range(_lv.size()):
			iml.surface_set_color(_lc[i]); iml.surface_add_vertex(_lv[i])
		iml.surface_end()
	_lines.mesh = iml
	var imx := ImmediateMesh.new()
	if _xv.size() > 0:
		imx.surface_begin(Mesh.PRIMITIVE_TRIANGLES)
		for i in range(_xv.size()):
			imx.surface_set_color(_xc[i]); imx.surface_add_vertex(_xv[i])
		imx.surface_end()
	_fxAdd.mesh = imx
	var ima := ImmediateMesh.new()
	if _av.size() > 0:
		ima.surface_begin(Mesh.PRIMITIVE_TRIANGLES)
		for i in range(_av.size()):
			ima.surface_set_color(_ac[i]); ima.surface_add_vertex(_av[i])
		ima.surface_end()
	_aoMesh.mesh = ima

## DÉCOR du stage selon le PASSAGE THÉMÉ (disco/ice/casino/inferno/storm/void) ou normal.
## Chaque thème = palette + type de sol + néon distincts → les décors VARIENT à mesure qu'on avance.
func _decor() -> Dictionary:
	# ÉCRAN TITRE : thème FIXE (pas d'animation de couleur) → titre figé, pas la scène de jeu qui cycle.
	if game.status == "title" or game.status == "intro":
		return {"rainbow": false, "hue": 0.58, "sat": 0.62, "valK": 0.42, "hueSpeed": 0.0, "hueSpread": 0.12, "floor": "grid", "neon": Color(1.8, 2.5, 3.6)}
	var _s1 := maxi(1, game.stage())   # PREMIERS niveaux primaires, PRIORITAIRES sur les passages
	# PREMIERS NIVEAUX (1-6) : COULEURS PRIMAIRES franches et UNIES (rouge, bleu, jaune, vert, orange,
	# violet) — demandé par David. Épuré, sans animation ni dégradé. Cosmétique only.
	if _s1 <= 6:
		var prim := [
			{"h": 0.0,  "s": 0.90, "v": 0.55, "fl": "checker_soft"},  # 1 ROUGE
			{"h": 0.60, "s": 0.92, "v": 0.55, "fl": "grid"},          # 2 BLEU
			{"h": 0.14, "s": 0.95, "v": 0.62, "fl": "checker_soft"},  # 3 JAUNE
			{"h": 0.34, "s": 0.85, "v": 0.50, "fl": "grid"},          # 4 VERT
			{"h": 0.07, "s": 0.95, "v": 0.60, "fl": "checker_soft"},  # 5 ORANGE
			{"h": 0.78, "s": 0.82, "v": 0.52, "fl": "grid"},          # 6 VIOLET
		]
		var pc: Dictionary = prim[(_s1 - 1) % prim.size()]
		var ph: float = float(pc["h"]); var ps: float = float(pc["s"])
		var pcol := Color.from_hsv(ph, ps, 1.0)
		return {
			"rainbow": false, "baseHue": ph, "hue": ph, "sat": ps, "valK": float(pc["v"]),
			"hueSpeed": 0.0, "hueSpread": 0.0, "floor": String(pc["fl"]),
			"neon": Color(0.5 + pcol.r * 2.3, 0.5 + pcol.g * 2.3, 0.5 + pcol.b * 2.3), "strobe": false,
		}
	var pt = game.passage_theme()
	var baseHue := fmod(float(maxi(1, game.stage()) - 1) * 0.137 + 0.58, 1.0)
	match pt:
		"disco":   return {"rainbow": true,  "baseHue": baseHue, "sat": 0.95, "valK": 0.55, "hueSpeed": 0.5,  "hueSpread": 1.0,  "floor": "disco",        "neon": Color(2.8, 2.2, 3.4)}
		"ice":     return {"rainbow": false, "hue": 0.55,        "sat": 0.30, "valK": 0.72, "hueSpeed": 0.0,  "hueSpread": 0.0,  "floor": "ice",          "neon": Color(2.6, 3.2, 3.6)}
		"casino":  return {"rainbow": false, "hue": 0.13,        "sat": 0.86, "valK": 0.72, "hueSpeed": 0.0,  "hueSpread": 0.0,  "floor": "casino",       "neon": Color(3.4, 2.6, 0.7)}
		"inferno": return {"rainbow": false, "hue": 0.03,        "sat": 0.92, "valK": 0.46, "hueSpeed": 0.0,  "hueSpread": 0.04, "floor": "lava",         "neon": Color(3.4, 1.1, 0.25)}
		"storm":   return {"rainbow": false, "hue": 0.60,        "sat": 0.45, "valK": 0.36, "hueSpeed": 0.0,  "hueSpread": 0.05, "floor": "grid",         "neon": Color(2.4, 2.8, 3.6), "strobe": true}
		"void":    return {"rainbow": false, "hue": 0.78,        "sat": 0.65, "valK": 0.22, "hueSpeed": 0.02, "hueSpread": 0.10, "floor": "stars",        "neon": Color(2.4, 1.6, 3.4)}
	# Stages NORMAUX : THÈME DISTINCT À CHAQUE NIVEAU en mélangeant TOUS les leviers (teinte, saturation,
	# luminosité, vitesse d'animation, étalement de teinte, type de sol/effet) → chaque stage a son ambiance.
	# Cosmétique only (n'affecte pas le gameplay/golden). Déterministe par numéro de stage (pas de RNG).
	var sN := maxi(1, game.stage())
	# 1 stage sur 5 = DÉCOR COULEUR UNIE simple et épurée (blanc / rouge / bleu / jaune / vert),
	# sans animation ni dégradé → contraste reposant avec les stages aux thèmes riches.
	if sN % 5 == 3:
		var simples := [
			{"h": 0.0,  "s": 0.0,  "v": 0.82, "fl": "grid"},          # BLANC
			{"h": 0.0,  "s": 0.88, "v": 0.50, "fl": "checker_soft"},  # ROUGE
			{"h": 0.60, "s": 0.88, "v": 0.52, "fl": "grid"},          # BLEU
			{"h": 0.14, "s": 0.92, "v": 0.60, "fl": "checker_soft"},  # JAUNE
			{"h": 0.33, "s": 0.85, "v": 0.50, "fl": "grid"},          # VERT
		]
		var sp: Dictionary = simples[(sN / 5) % simples.size()]
		var sh: float = float(sp["h"]); var ss: float = float(sp["s"])
		var scol := Color.from_hsv(sh, maxf(ss, 0.15), 1.0)
		return {
			"rainbow": false, "baseHue": sh, "hue": sh, "sat": ss, "valK": float(sp["v"]),
			"hueSpeed": 0.0, "hueSpread": 0.0, "floor": String(sp["fl"]),
			"neon": Color(0.5 + scol.r * 2.3, 0.5 + scol.g * 2.3, 0.5 + scol.b * 2.3), "strobe": false,
		}
	var hue: float = fmod(float(sN) * 0.2391 + 0.07, 1.0)                       # couleur bien distincte par stage
	var sat: float = 0.52 + 0.44 * absf(sin(float(sN) * 1.27))                  # pastel ↔ vif selon le stage
	var valK: float = 0.32 + 0.30 * absf(sin(float(sN) * 0.73 + 1.1))          # sombre ↔ clair selon le stage
	# ANTI-MARRON : une teinte orange/jaune (0..0.17) SOMBRE et désaturée vire au MARRON (boueux, moche).
	# Dans cette plage on FORCE le vif (haute saturation + valeur) → orange/or franc, jamais marron.
	if hue < 0.17:
		sat = maxf(sat, 0.90)
		valK = maxf(valK, 0.66)
	# COULEUR COMMUNE (paroies = murs/portes = obstacles), FIXE par niveau, qui CHANGE à chaque stage.
	# EXCEPTION : niveaux 10/20/30/40/50 → la couleur BOUCLE en arc-en-ciel pendant tout le niveau.
	var milestone: bool = sN % 10 == 0
	var floors := ["grid", "checker_soft", "stars", "casino", "ice"]           # « jungle » (bois marron) retiré
	var fl: String = floors[sN % floors.size()]                                # type de sol qui change par stage
	var nc := Color.from_hsv(hue, 0.92, 1.0)
	var neon := Color(0.55 + nc.r * 2.7, 0.55 + nc.g * 2.7, 0.55 + nc.b * 2.7)  # néon HDR dérivé de la teinte
	return {
		"rainbow": milestone,
		"baseHue": hue, "hue": hue,
		"sat": (0.88 if milestone else sat), "valK": (0.55 if milestone else valK),
		"hueSpeed": (0.16 if milestone else 0.0),                              # arc-en-ciel qui boucle aux paliers de 10
		"hueSpread": (0.55 if milestone else 0.06), "floor": fl, "neon": neon,
		"strobe": false,
	}

func _walls_segmented(pZ: float, HW: float, HH: float, d: Dictionary) -> void:
	var t := game.time
	var lm := game.light_mode()
	var valMul := 1.0
	if lm == "pulse":
		valMul = 0.65 + 0.35 * sin(t * 3.0)
	elif lm == "strobe" or d.get("strobe", false):
		valMul = 1.0 if int(t * 12.0) % 2 == 0 else 0.35
	elif lm == "dark":
		valMul = 0.60
	var sat: float = d["sat"]
	var valK: float = d["valK"]
	var bounds: Array = [0.0]
	var z := RING_SPACING - fmod(pZ, RING_SPACING)
	while z < DRAW:
		if z > 0.5:
			bounds.append(z)
		z += RING_SPACING
	bounds.append(DRAW)
	for i in range(bounds.size() - 1):
		var za: float = bounds[i]
		var zb: float = bounds[i + 1]
		var df := (za + zb) * 0.5 / DRAW
		# FOG / PROFONDEUR : plus c'est LOIN, plus c'est FONCÉ (le fond se fond dans le noir). Courbe douce
		# (pas de bandes) → on sent la profondeur du couloir, comme demandé.
		var dsh := 0.22 + 0.78 * pow(clampf(1.0 - df, 0.0, 1.0), 0.9)
		var hue: float
		if d["rainbow"]:
			hue = fmod(float(d["baseHue"]) + t * float(d["hueSpeed"]) + df * float(d["hueSpread"]) + 1.0, 1.0)
		else:
			hue = fmod(float(d["hue"]) + df * float(d["hueSpread"]) + t * float(d["hueSpeed"]) + 1.0, 1.0)
		var v := dsh * valMul * valK
		var cs := Color.from_hsv(hue, sat, v)
		var cc := Color.from_hsv(hue, sat * 0.92, v * 0.50)
		_fq(_p3(-HW, -HH, za), _p3(HW, -HH, za), _p3(HW, -HH, zb), _p3(-HW, -HH, zb), cc)   # plafond
		_fq(_p3(-HW, -HH, za), _p3(-HW, HH, za), _p3(-HW, HH, zb), _p3(-HW, -HH, zb), cs)   # gauche
		_fq(_p3(HW, -HH, za), _p3(HW, HH, za), _p3(HW, HH, zb), _p3(HW, -HH, zb), cs)        # droite
		_floor_seg(d, za, zb, pZ, HW, HH, valMul * dsh, t, hue)
		_rim_light_segs(za, zb, HW, HH, d)
		_ao_corners(za, zb, HW, HH)
	# cap du fond
	var farHue := fmod((float(d.get("baseHue", d.get("hue", 0.6))) if d.get("rainbow") else float(d.get("hue", d.get("baseHue", 0.6)))) + t * float(d.get("hueSpeed", 0.0)), 1.0)
	_fq(_p3(-HW, -HH, DRAW), _p3(HW, -HH, DRAW), _p3(HW, HH, DRAW), _p3(-HW, HH, DRAW), Color.from_hsv(farHue, sat * 0.75, 0.16 * valMul))
	# (cadre proche néon retiré : « cadre blanc » moche autour de l'écran, signalé par David)

## Sol d'un segment, STYLE selon le thème (damier disco / glace scintillante / lave glowante / etc.).
func _floor_seg(d: Dictionary, za: float, zb: float, pZ: float, HW: float, HH: float, baseV: float, t: float, hue: float) -> void:
	var ringIdx := int(floor((pZ + (za + zb) * 0.5) / RING_SPACING))
	var fm: String = d["floor"]
	var nx := 6
	for cxi in range(nx):
		var fx0 := -HW + 2.0 * HW * cxi / nx
		var fx1 := -HW + 2.0 * HW * (cxi + 1) / nx
		var checker := (cxi + ringIdx) % 2 == 0
		# SOL = MÊMES TONS que les murs : damier clair/sombre de la TEINTE du stage (plus de couleur qui
		# jure). On garde juste de discrets points brillants dans la même teinte pour la texture.
		var fsat: float = float(d.get("sat", 0.8))
		var col := Color.from_hsv(hue, fsat * 0.82, (0.50 if checker else 0.16) * baseV)
		if not game.balls.is_empty():   # RIPPLE : le sol s'illumine en néon sous/autour de la bille
			var _bb = game.balls[0]
			var _dx: float = (fx0 + fx1) * 0.5 - _bb.x
			var _dz: float = (za + zb) * 0.5 - (_bb.z - pZ)
			var _k: float = clampf(1.0 - sqrt(_dx * _dx + _dz * _dz) / 300.0, 0.0, 1.0)
			if _k > 0.01:
				var _nn: Color = d["neon"]
				col = Color(col.r + _nn.r * 0.42 * _k, col.g + _nn.g * 0.42 * _k, col.b + _nn.b * 0.42 * _k)
		if checker and (cxi * 7 + ringIdx * 13) % 4 == 0:
			var gx := (fx0 + fx1) * 0.5; var gz := (za + zb) * 0.5
			_seg(_p3(gx - 4, HH - 3, gz), _p3(gx + 4, HH - 3, gz), Color.from_hsv(hue, fsat * 0.4, 0.9 * baseV))
		_fq(_p3(fx0, HH, za), _p3(fx1, HH, za), _p3(fx1, HH, zb), _p3(fx0, HH, zb), col)

## Cible latérale de la caméra : le TROU du mur le plus proche devant (pondéré par la proximité) → la
## caméra glisse vers l'ouverture en l'approchant, on passe PAR le trou. Centre si rien devant.
func _cam_target() -> Vector2:
	if game.status != "playing":
		return Vector2.ZERO
	var best = null
	var bz := INF
	for w in game.gates:
		if w.get("bossWall") or w.get("brickWall") != null:
			continue
		var gz: float = w["z"] - game.playerZ
		if gz <= -30.0 or gz > 750.0:
			continue
		if gz < bz:
			bz = gz
			best = w
	if best == null:
		return Vector2.ZERO
	var gap := Level.gate_gap(best, game.time)
	var wgt := clampf(1.0 - maxf(bz, 0.0) / 750.0, 0.0, 1.0)
	wgt = wgt * wgt   # accentue à l'approche
	return Vector2(float(gap["x"]) * S * wgt, -float(gap["y"]) * S * wgt)

func _gate3d(w: Dictionary, zr: float, theme: Color) -> void:
	if w.get("brickWall") != null:
		return   # mur de briques : aucun mur marqueur dessiné (fini le « mur derrière »)
	var fade := _fade(zr)
	# MUR/PORTE = MÊME couleur que les paroies (couloir), juste un peu plus clair (face caméra). Couleur
	# COMMUNE pilotée par _decor() → fini « paroie marron + mur rose ». Arc-en-ciel aux paliers de 10.
	var d := _decor()
	var ghue: float = fmod(float(d["baseHue"]) + game.time * float(d.get("hueSpeed", 0.0)), 1.0) if d.get("rainbow") else float(d["hue"])
	var k := clampf(float(d.get("valK", 0.5)) * (0.85 + 0.5 * fade) + 0.14, 0.0, 1.0)
	var fill := Color.from_hsv(ghue, float(d.get("sat", 0.82)), k)
	var HW := float(C.HALF_W)
	var HH := float(C.HALF_H)
	if w.get("kind") == "multi":
		var tick := Level.tick_of(game.time)
		var cols: int = int(w["gridCols"]); var rows: int = int(w["gridRows"])
		for cc in range(cols):
			for rr in range(rows):
				if Level.gate_cell_open(w, cc, rr, tick):
					continue
				var x0 := -HW + 2.0 * HW * cc / cols; var x1 := -HW + 2.0 * HW * (cc + 1) / cols
				var y0 := -HH + 2.0 * HH * rr / rows; var y1 := -HH + 2.0 * HH * (rr + 1) / rows
				_fq(_p3(x0, y0, zr), _p3(x1, y0, zr), _p3(x1, y1, zr), _p3(x0, y1, zr), fill)
				_loop([_p3(x0, y0, zr), _p3(x1, y0, zr), _p3(x1, y1, zr), _p3(x0, y1, zr)], Color(1, 1, 1, 0.4 * fade + 0.1))
		return
	var gap := Level.gate_gap(w, game.time)
	var hl := maxf(-HW, gap["x"] - gap["hw"]); var hr := minf(HW, gap["x"] + gap["hw"])
	var ht := maxf(-HH, gap["y"] - gap["hh"]); var hb := minf(HH, gap["y"] + gap["hh"])
	if ht > -HH + 1.0:
		_fq(_p3(-HW, -HH, zr), _p3(HW, -HH, zr), _p3(HW, ht, zr), _p3(-HW, ht, zr), fill)
	if hb < HH - 1.0:
		_fq(_p3(-HW, hb, zr), _p3(HW, hb, zr), _p3(HW, HH, zr), _p3(-HW, HH, zr), fill)
	if hl > -HW + 1.0:
		_fq(_p3(-HW, ht, zr), _p3(hl, ht, zr), _p3(hl, hb, zr), _p3(-HW, hb, zr), fill)
	if hr < HW - 1.0:
		_fq(_p3(hr, ht, zr), _p3(HW, ht, zr), _p3(HW, hb, zr), _p3(hr, hb, zr), fill)
	if hr - hl > 6.0 and hb - ht > 6.0:
		# Cadre de l'OUVERTURE qui brille (couleur néon du thème) → lecture « porte/portail » nette, et le
		# bord qui glisse rend le mouvement (porte ascenseur) visible. Double trait = halo.
		var nf: Color = d["neon"]
		_loop([_p3(hl, ht, zr), _p3(hr, ht, zr), _p3(hr, hb, zr), _p3(hl, hb, zr)], Color(nf.r, nf.g, nf.b, 0.75 * fade + 0.2))
		var e := 7.0
		_loop([_p3(hl - e, ht - e, zr), _p3(hr + e, ht - e, zr), _p3(hr + e, hb + e, zr), _p3(hl - e, hb + e, zr)], Color(nf.r, nf.g, nf.b, 0.30 * fade))

func _obstacle3d(o: Dictionary, ctr: Dictionary, zr: float, d: Dictionary, active := true, broken := false) -> void:
	var fade := _fade(zr)
	var w := float(o["w"]) / 2.0
	var h := float(o["h"]) / 2.0
	var cx: float = ctr["x"]; var cy: float = ctr["y"]
	# teinte du décor courant → obstacles cohérents avec l'ambiance
	var dh: float = fmod((float(d["baseHue"]) if d.get("rainbow") else float(d["hue"])) + game.time * float(d.get("hueSpeed", 0.0)) + 1.0, 1.0)
	var nn: Color = d["neon"]
	var sat: float = float(d.get("sat", 0.8))
	var val: float = clampf(float(d.get("valK", 0.5)) * 1.18 + 0.08, 0.0, 1.0)
	var col := Color.from_hsv(dh, sat, val)   # obstacles = même teinte que les murs, sans couleur étrangère
	var f := Color(col.r * (0.4 + 0.6 * fade), col.g * (0.4 + 0.6 * fade), col.b * (0.4 + 0.6 * fade))
	var p0 := _p3(cx - w, cy - h, zr); var p1 := _p3(cx + w, cy - h, zr); var p2 := _p3(cx + w, cy + h, zr); var p3 := _p3(cx - w, cy + h, zr)
	if broken:
		var core := Color(f.r * 0.62, f.g * 0.62, f.b * 0.62)
		var hot := Color(minf(col.r * 2.4, 3.0), minf(col.g * 2.4, 3.0), minf(col.b * 2.4, 3.0), 0.85 * fade + 0.25)
		var gap := 0.12
		_fq(_p3(cx - w, cy - h, zr), _p3(cx - w * gap, cy - h, zr), _p3(cx - w * 0.18, cy - h * gap, zr), _p3(cx - w, cy - h * 0.18, zr), core)
		_fq(_p3(cx + w * gap, cy - h, zr), _p3(cx + w, cy - h, zr), _p3(cx + w, cy - h * 0.18, zr), _p3(cx + w * 0.18, cy - h * gap, zr), core)
		_fq(_p3(cx - w, cy + h * 0.18, zr), _p3(cx - w * 0.18, cy + h * gap, zr), _p3(cx - w * gap, cy + h, zr), _p3(cx - w, cy + h, zr), core)
		_fq(_p3(cx + w * 0.18, cy + h * gap, zr), _p3(cx + w, cy + h * 0.18, zr), _p3(cx + w, cy + h, zr), _p3(cx + w * gap, cy + h, zr), core)
		_loop([p0, p1, p2, p3], hot)
		var seed := absf(float(o["x"])) * 0.017 + absf(float(o["y"])) * 0.013 + float(o["z"]) * 0.0009
		var c0 := _p3(cx + sin(seed * 5.0) * w * 0.18, cy + cos(seed * 6.0) * h * 0.18, zr)
		for i in range(7):
			var a := seed * 3.0 + float(i) * 0.897
			var rx := cx + cos(a) * w * (0.35 + 0.55 * fmod(seed + float(i) * 0.31, 1.0))
			var ry := cy + sin(a) * h * (0.35 + 0.55 * fmod(seed + float(i) * 0.47, 1.0))
			_seg(c0, _p3(rx, ry, zr), hot)
		_seg(_p3(cx - w * 0.8, cy - h * 0.8, zr), _p3(cx + w * 0.8, cy + h * 0.8, zr), hot)
		_seg(_p3(cx + w * 0.8, cy - h * 0.8, zr), _p3(cx - w * 0.8, cy + h * 0.8, zr), hot)
		return
	if not active:
		var ghost_fill := Color(f.r * 0.34, f.g * 0.34, f.b * 0.34)
		var ghost := Color(col.r * 1.6, col.g * 1.6, col.b * 1.6, 0.35 * fade + 0.12)
		_fq(p0, p1, p2, p3, ghost_fill)
		_loop([p0, p1, p2, p3], ghost)
		var ins0 := 0.78
		_loop([_p3(cx - w * ins0, cy - h * ins0, zr), _p3(cx + w * ins0, cy - h * ins0, zr), _p3(cx + w * ins0, cy + h * ins0, zr), _p3(cx - w * ins0, cy + h * ins0, zr)], ghost)
		return
	if o.get("kind") == "brick":
		# COULEUR UNIE + EFFET FRAGILITÉ : remplissage uni puis fines FISSURES sombres en étoile (motif
		# déterministe par brique → pas de scintillement) qui disent « cassable ». Contour sombre discret.
		_fq(p0, p1, p2, p3, f)
		var dk := Color(f.r * 0.4, f.g * 0.4, f.b * 0.45, 0.5 * fade + 0.22)
		var se := absf(float(o["x"])) * 0.0131 + absf(float(o["y"])) * 0.0173 + float(o["z"]) * 0.0007
		var fxp := cx + sin(se * 9.0) * w * 0.22
		var fyp := cy + cos(se * 7.0) * h * 0.22
		for ci in range(5):
			var ea := se * 4.0 + float(ci) * 1.257
			var el := 0.55 + 0.45 * fmod(se * 3.0 + float(ci), 1.0)
			_seg(_p3(fxp, fyp, zr), _p3(cx + cos(ea) * w * el, cy + sin(ea) * h * el, zr), dk)
		_loop([p0, p1, p2, p3], Color(0, 0, 0, 0.3 * fade + 0.12))
	else:
		# BLOC SOLIDE : même couleur que les murs, séparé par valeur/contour et non par une autre teinte.
		_fq(p0, p1, p2, p3, f)
		_loop([p0, p1, p2, p3], Color(0, 0, 0, 0.5 * fade + 0.25))   # arête NOIRE : sépare du mur
		var ins := 0.85
		var ec := Color(minf(col.r * 2.2, 3.0), minf(col.g * 2.2, 3.0), minf(col.b * 2.2, 3.0), 0.92 * fade + 0.3)
		_loop([_p3(cx - w * ins, cy - h * ins, zr), _p3(cx + w * ins, cy - h * ins, zr), _p3(cx + w * ins, cy + h * ins, zr), _p3(cx - w * ins, cy + h * ins, zr)], ec)   # arête NÉON vive (panneau plein)
	if o.get("boss") != null:
		_seg(p0, p2, Color(nn.r, nn.g, nn.b, 0.45)); _seg(p1, p3, Color(nn.r, nn.g, nn.b, 0.45))

func _powerup3d(pw: Dictionary, zr: float) -> void:
	var col := _powerup_color(pw.get("kind"))
	var sx := 42.0; var sy := 42.0
	var t := game.time * 2.2
	var x: float = pw["x"]; var y: float = pw["y"]
	var top := _p3(x, y - sy, zr); var bot := _p3(x, y + sy, zr)
	var eq := []
	for i in range(4):
		var a := t + i * PI / 2.0
		eq.append(_p3(x + cos(a) * sx, y, zr - sin(a) * sx))
	for i in range(4):
		_seg(eq[i], eq[(i + 1) % 4], col)
		_seg(eq[i], top, col)
		_seg(eq[i], bot, col)

func _magnet3d(m: Dictionary, zr: float) -> void:
	var side: int = int(m["side"])
	var HW := float(C.HALF_W); var HH := float(C.HALF_H)
	var col := Color(0.6, 0.5, 1.0, 0.8)
	var x := 0.0; var y := 0.0
	if side == 0: x = -HW
	elif side == 1: x = HW
	elif side == 2: y = -HH
	else: y = HH
	for i in range(3):
		var zz := zr + (i - 1) * 40.0
		_loop([_p3(x - 24, y - 24, zz), _p3(x + 24, y - 24, zz), _p3(x + 24, y + 24, zz), _p3(x - 24, y + 24, zz)], col)

func _powerup_color(kind) -> Color:
	match kind:
		"life": return Color(0.3, 1.0, 0.4)
		"bigger", "twin": return Color(0.4, 0.9, 1.0)
		"glue": return Color(0.9, 0.8, 0.3)
		"slow": return Color(0.5, 0.7, 1.0)
		"multi": return Color(0.6, 1.0, 0.7)
		"pierce": return Color(1.0, 0.6, 1.0)
		"shield": return Color(0.7, 0.9, 1.0)
		"x2": return Color(1.0, 0.9, 0.3)
		"fast": return Color(1.0, 0.4, 0.3)
		"fog": return Color(0.6, 0.5, 0.6)
	return Color(0.5, 1.0, 0.6)

## Couleur HDR du cadre raquette : même teinte que le niveau par défaut ; couleur du POWER-UP ramassé
## pendant ~5 s (pulsée) après collecte.
func _paddle_color() -> Color:
	var t: float = game.time
	if game.lastPowerKind != _prevPowerKind:
		_prevPowerKind = game.lastPowerKind
		_powerColorT = t
	if game.lastPowerKind != "" and t - _powerColorT < 5.0:
		var pulse := 0.65 + 0.5 * sin(t * 12.0)
		return _powerup_color(game.lastPowerKind) * (2.8 * pulse)   # ×2.8 → HDR (glow), pulsé
	var pc := _theme()
	return Color(pc.r * 1.75, pc.g * 1.75, pc.b * 1.75)             # raquette lisible, sans couleur étrangère au niveau

## ÉCRAN TITRE : vue À L'ÉPAULE d'une grosse bille chrome DANS le couloir. Caméra derrière + au-dessus,
## regard par-dessus la bille vers le fond → perspective 3e personne. La bille reflète le couloir néon.
func _title_view(_dt: float) -> void:
	if _ball == null or cam == null:
		return
	var bz := -1.2                                  # bille un peu DANS le couloir (z<=0 = couloir)
	var by := float(C.HALF_H) * 0.20 * S            # un poil sous le centre
	_ball.visible = true
	_ball.scale = Vector3.ONE * 4.2                 # GROSSE bille (héros du titre)
	_ball.position = Vector3(0.0, by, bz)
	if _refProbe != null:
		_refProbe.global_position = _ball.global_position
	cam.position = Vector3(float(C.HALF_W) * 0.28 * S, by + float(C.HALF_H) * 0.5 * S, bz + 3.0)
	cam.look_at(Vector3(0.0, by * 0.4, bz - 8.0))   # regarde PAR-DESSUS la bille vers le fond du couloir

## LOOK de la bille selon le THÈME : disco = boule à FACETTES arc-en-ciel ; feu (lave), givre (glace),
## void (étoiles)… sinon chrome pur. Le matériau/mesh changent le temps du niveau.
func _apply_ball_theme() -> void:
	var fl := String(_decor().get("floor", ""))
	match fl:
		"disco":
			if _ball.mesh != _ballMeshDisco:
				_ball.mesh = _ballMeshDisco                              # FACETTES (boîte de nuit)
			_ballMat.emission_enabled = true
			_ballMat.emission = Color.from_hsv(fmod(game.time * 0.55, 1.0), 0.95, 1.0)  # arc-en-ciel qui tourne
			_ballMat.emission_energy_multiplier = 0.85
			_ballMat.roughness = 0.14
		"lava":
			if _ball.mesh != _ballMeshNormal:
				_ball.mesh = _ballMeshNormal
			_ballMat.emission_enabled = true
			_ballMat.emission = Color(2.6, 0.6, 0.12)                    # boule de FEU
			_ballMat.emission_energy_multiplier = 0.55
			_ballMat.roughness = 0.06
		"ice":
			if _ball.mesh != _ballMeshNormal:
				_ball.mesh = _ballMeshNormal
			_ballMat.emission_enabled = true
			_ballMat.emission = Color(0.5, 0.9, 1.3)                     # GIVRE froid
			_ballMat.emission_energy_multiplier = 0.22
			_ballMat.roughness = 0.0
		"stars":
			if _ball.mesh != _ballMeshNormal:
				_ball.mesh = _ballMeshNormal
			_ballMat.emission_enabled = true
			_ballMat.emission = Color(0.7, 0.35, 1.4)                    # VOID violet
			_ballMat.emission_energy_multiplier = 0.40
			_ballMat.roughness = 0.02
		_:
			if _ball.mesh != _ballMeshNormal:
				_ball.mesh = _ballMeshNormal
			_ballMat.emission_enabled = false                           # chrome pur (défaut)
			_ballMat.roughness = 0.0

## RAQUETTE : cadre à TRAIT ÉPAIS (4 barres pleines) au plan joueur, dans son mesh no_depth_test
## → toujours entièrement visible (jamais masquée par parois/cadre, jamais coupée hors écran).
func _update_paddle3d() -> void:
	# ÉCRAN TITRE : pas de raquette (vue à l'épaule de la bille uniquement).
	var hide_pad := game.status == "title" or game.status == "intro"
	_paddleMesh.visible = not hide_pad
	_paddleGlass.visible = not hide_pad
	if hide_pad:
		return
	var hw := game.paddle.eff_hw()
	var hh := game.paddle.eff_hh()
	var sqx := 1.0
	var sqy := 1.0
	var pdh := game.time - _padHitT
	if pdh >= 0.0 and pdh < 0.24:
		var osc := exp(-pdh * 13.0) * sin(pdh * 42.0)
		sqx = 1.0 + 0.18 * osc
		sqy = 1.0 - 0.13 * osc
	hw *= sqx
	hh *= sqy
	var x := clampf(game.paddle.x, -maxf(0.0, float(C.HALF_W) - hw), maxf(0.0, float(C.HALF_W) - hw))
	var y := clampf(game.paddle.y, -maxf(0.0, float(C.HALF_H) - hh), maxf(0.0, float(C.HALF_H) - hh))
	var t := 7.0   # trait FIN façon original (l'épais faisait moche sur écran étroit)
	var col := _paddle_color()
	var im := ImmediateMesh.new()
	im.surface_begin(Mesh.PRIMITIVE_TRIANGLES)
	_pq(im, x - hw, y - hh, x + hw, y - hh + t, col)   # barre haut
	_pq(im, x - hw, y + hh - t, x + hw, y + hh, col)   # barre bas
	_pq(im, x - hw, y - hh, x - hw + t, y + hh, col)   # barre gauche
	_pq(im, x + hw - t, y - hh, x + hw, y + hh, col)   # barre droite
	# AURA BOUCLIER : champ MAGNÉTIQUE animé (anneaux cyan pulsés en expansion) autour de la raquette.
	if game.shieldOn:
		var pul: float = 0.5 + 0.5 * sin(game.time * 6.0)
		for ring in range(3):
			var e: float = 10.0 + float(ring) * 16.0 + pul * 12.0
			var ta: float = 4.0 + 2.0 * pul
			var ac := Color(0.4, 1.9, 2.7, (0.72 - float(ring) * 0.18) * (0.55 + 0.45 * pul))
			_pq(im, x - hw - e, y - hh - e, x + hw + e, y - hh - e + ta, ac)
			_pq(im, x - hw - e, y + hh + e - ta, x + hw + e, y + hh + e, ac)
			_pq(im, x - hw - e, y - hh - e, x - hw - e + ta, y + hh + e, ac)
			_pq(im, x + hw + e - ta, y - hh - e, x + hw + e, y + hh + e, ac)
	im.surface_end()
	_paddleMesh.mesh = im
	# VITRE : un quad couvrant l'intérieur du cadre (verre translucide, on voit le couloir au travers)
	var gi := ImmediateMesh.new()
	gi.surface_begin(Mesh.PRIMITIVE_TRIANGLES)
	_pq(gi, x - hw + t, y - hh + t, x + hw - t, y + hh - t, col)
	gi.surface_end()
	_paddleGlass.mesh = gi

## Quad plein (au plan joueur zr=0) pour les barres de la raquette.
func _pq(im: ImmediateMesh, x0: float, y0: float, x1: float, y1: float, col: Color) -> void:
	var a := _p3(x0, y0, 0.0)
	var b := _p3(x1, y0, 0.0)
	var c := _p3(x1, y1, 0.0)
	var d := _p3(x0, y1, 0.0)
	im.surface_set_color(col); im.surface_add_vertex(a)
	im.surface_set_color(col); im.surface_add_vertex(b)
	im.surface_set_color(col); im.surface_add_vertex(c)
	im.surface_set_color(col); im.surface_add_vertex(a)
	im.surface_set_color(col); im.surface_add_vertex(c)
	im.surface_set_color(col); im.surface_add_vertex(d)

func _update_ball() -> void:
	if game.balls.is_empty():
		_ball.visible = false
		return
	var b = game.balls[0]
	var bx := clampf(b.x, -float(C.HALF_W) + float(C.BALL_R), float(C.HALF_W) - float(C.BALL_R))
	var by := clampf(b.y, -float(C.HALF_H) + float(C.BALL_R), float(C.HALF_H) - float(C.BALL_R))
	_ball.visible = true
	_ball.scale = Vector3.ONE   # taille NORMALE en jeu (annule le scale de la vue titre)
	_ball.position = _p3(bx, by, maxf(0.0, b.z - game.playerZ))
	if _refProbe != null:
		_refProbe.global_position = _ball.global_position   # la sonde suit la bille → reflets du couloir local
	if not b.stuck:                                # trail : positions absolues récentes
		_trail.append(Vector3(bx, by, b.z))
		if _trail.size() > 14:
			_trail.remove_at(0)
	else:
		_trail.clear()

# --------------------------------------------------------------- INPUT
## Timbre des rebonds (paddle) selon le décor courant → SFX par ambiance (règle musique-titre respectée).
func _decor_mat(d: Dictionary) -> String:
	match d.get("floor", ""):
		"ice": return "glass"
		"lava": return "iron"
		"casino": return "gold"
		"jungle": return "wood"
		"stars": return "gem"
		"grid": return "plasma"
		"disco": return "plasma"
	return "iron"

## Réaction visuelle à un event du cœur : particules + shake + squash raquette.
func _react_event(ev: Dictionary) -> void:
	var et := String(ev.get("type", ""))
	var ez: float = game.playerZ + float(ev.get("depth", 0.0))
	var ex: float = float(ev.get("x", 0.0))
	var ey: float = float(ev.get("y", 0.0))
	if et in ["break", "perfect", "cleared"] and game.time - _lastShockT > 0.14:   # ANNEAU DE CHOC : GROS impacts seulement
		_lastShockT = game.time
		var scol := Color(2.4, 1.3, 0.5) if et == "break" else (Color(2.4, 2.0, 0.9) if et == "perfect" else Color(2.0, 2.4, 3.0))
		_shocks.append({"x": ex, "y": ey, "z": ez, "t0": game.time, "col": scol})
		if _shocks.size() > 2:
			_shocks.pop_front()
	match et:
		"paddle", "perfect":
			_padHitT = game.time
			if et == "perfect":
				_spawn_burst(ex, ey, game.playerZ + 30.0, Color(1.0, 0.9, 0.4), 10)
				_shakeT = maxf(_shakeT, 0.30)
				_flashT = maxf(_flashT, 0.16)
		"cleared":
			# FRANCHISSEMENT de mur : moment gratifiant — éclat blanc/thème + léger shake.
			_spawn_burst(ex, ey, ez, Color(1.0, 1.0, 1.0), 10)
			_shakeT = maxf(_shakeT, 0.18)
		"lose":
			# PERTE DE VIE : feedback FRANC — flash rouge plein cadre + secousse forte + éclat sur la raquette.
			_spawn_burst(game.paddle.x, game.paddle.y, game.playerZ, Color(1.0, 0.15, 0.2), 16)
			_shakeT = maxf(_shakeT, 0.45)
			_loseFlashT = 0.30   # flash ROUGE dédié (distinct du flash blanc d'impact)
		"wallX", "wallY":
			var wc := _theme()
			_spawn_burst(ex, ey, ez, Color(wc.r, wc.g, wc.b), 4)
		"gate":
			var gc := _theme()
			_spawn_burst(ex, ey, ez, Color(gc.r, gc.g, gc.b), 6)
		"break":
			var bc := _theme()
			_spawn_burst(ex, ey, ez, Color(bc.r, bc.g, bc.b), 12)
			_shakeT = maxf(_shakeT, 0.40)
			_flashT = maxf(_flashT, 0.18)
		"powerup":
			_spawn_burst(ex, ey, ez, Color(0.5, 1.0, 0.6), 8)
		"obstacle":
			var oc := _theme()
			_spawn_burst(ex, ey, ez, Color(oc.r, oc.g, oc.b), 5)

func _spawn_burst(x: float, y: float, z: float, col: Color, n: int) -> void:
	for _i in range(n):
		var ang := randf() * TAU
		var sp := 90.0 + randf() * 230.0
		var vz := (randf() - 0.5) * 340.0
		_particles.append({"p": Vector3(x, y, z), "v": Vector3(cos(ang) * sp, sin(ang) * sp, vz), "life": 0.26 + randf() * 0.20, "col": col})
	if _particles.size() > 180:
		_particles = _particles.slice(_particles.size() - 180)

func _update_particles(dt: float) -> void:
	for p in _particles:
		p["p"] += p["v"] * dt
		p["v"].y += 500.0 * dt
		p["life"] -= dt
	_particles = _particles.filter(func(p): return p["life"] > 0.0)

func _just(code: int) -> bool:
	var down := Input.is_key_pressed(code)
	var was: bool = _prev.get(code, false)
	_prev[code] = down
	return down and not was

## MULTITOUCH iPhone (porté de la version 2D) : tap court = lancer, drag relatif = raquette (gèle au lâcher).
func _input(event: InputEvent) -> void:
	if event is InputEventScreenTouch:
		if event.pressed:
			_touches[event.index] = event.position
			_touchMode = true
			_titleSinceMs = Time.get_ticks_msec()   # toute activité tactile relance le compteur d'inactivité
			if _firstTouch == -1:
				_firstTouch = event.index
				_dragFrom = event.position
				_dragPad = Vector2(inp.paddleX, inp.paddleY)
				_tapT = 0.0
				_tapMoved = 0.0
		else:
			_touches.erase(event.index)
			if event.index == _firstTouch:
				if _tapT < 0.25 and _tapMoved < 20.0:
					_pendingTap = true   # contact court + peu bougé = TAP = lancer
				_firstTouch = -1
	elif event is InputEventScreenDrag:
		if _touches.has(event.index):
			_touches[event.index] = event.position
		if event.index == _firstTouch:
			_tapMoved += event.relative.length()

func _drive_demo_input() -> void:
	var old_human := DemoBot.human_speed
	var old_avoid := DemoBot.avoid_obstacles
	var old_speed: float = DemoBot.PAD_HUMAN_SPEED
	DemoBot.human_speed = true
	DemoBot.avoid_obstacles = true
	DemoBot.PAD_HUMAN_SPEED = 2200.0
	DemoBot.demo_input(game, inp)
	inp.throttle = minf(inp.throttle, 1.0)
	inp.advanceFast = false
	DemoBot.human_speed = old_human
	DemoBot.avoid_obstacles = old_avoid
	DemoBot.PAD_HUMAN_SPEED = old_speed

func _gather_input(dt: float) -> void:
	if _just(KEY_D):
		demo = not demo
		_attract = false
	# MODE ATTRACT (arcade) : démo lancée par inactivité. Un VRAI toucher du joueur la quitte → retour titre.
	if _attract and demo:
		if _touches.size() > 0 or _just(KEY_SPACE):
			demo = false
			_attract = false
			_titleSinceMs = -1
			inp.quit = true            # → game.step repasse en "title"
			_touches.clear()
			return
		_drive_demo_input()
		if game.status == "gameover" or game.status == "win":
			game.start_game(1, 0.0)    # démo attract en BOUCLE
		return
	if demo:                            # démo --demo (ligne de commande)
		_drive_demo_input()
		if _just(KEY_R):
			inp.restart = true
		if game.status == "gameover" or game.status == "win":
			game.start_game(1, 0.0)
		return
	# Écran titre inactif : au bout de 10 s RÉELLES sans toucher, on passe en DÉMO automatiquement (attract).
	if game.status == "title":
		if _titleSinceMs < 0:
			_titleSinceMs = Time.get_ticks_msec()
		elif Time.get_ticks_msec() - _titleSinceMs >= 10000:
			_titleSinceMs = -1
			demo = true
			_attract = true
			game.start_game(1, 0.0)
			return
	elif game.status != "intro":
		_titleSinceMs = -1
	# === TACTILE === 1 doigt = raquette (drag RELATIF) · 2 = avance · 3 = boost · tap = lancer
	if _firstTouch != -1:
		_tapT += dt
	var nt: int = _touches.size()
	if nt > 0:
		var vp := get_viewport().get_visible_rect().size
		if _firstTouch != -1 and _touches.has(_firstTouch):
			var f: Vector2 = _touches[_firstTouch]
			inp.paddleX = clampf(_dragPad.x + (f.x - _dragFrom.x) / maxf(vp.x, 1.0) * 3.0, -1.0, 1.0)
			inp.paddleY = clampf(_dragPad.y + (f.y - _dragFrom.y) / maxf(vp.y, 1.0) * 3.0, -1.0, 1.0)
		var boost: bool = nt >= 3
		inp.advance = nt >= 2
		inp.advanceFast = boost
		inp.throttle = (C.FAST_FACTOR if boost else 1.0) if nt >= 2 else 0.0
		if _pendingTap:
			_pendingTap = false
			inp.launch = true
		return
	if _touchMode:
		inp.advance = false
		inp.advanceFast = false
		inp.throttle = 0.0
		if _pendingTap:
			_pendingTap = false
			inp.launch = true
		return
	var kx := (1.0 if Input.is_key_pressed(KEY_RIGHT) or Input.is_key_pressed(KEY_D) else 0.0) - (1.0 if Input.is_key_pressed(KEY_LEFT) or Input.is_key_pressed(KEY_A) else 0.0)
	var ky := (1.0 if Input.is_key_pressed(KEY_DOWN) or Input.is_key_pressed(KEY_S) else 0.0) - (1.0 if Input.is_key_pressed(KEY_UP) or Input.is_key_pressed(KEY_W) else 0.0)
	inp.paddleX = clampf(inp.paddleX + kx * 0.04, -1.0, 1.0)
	inp.paddleY = clampf(inp.paddleY + ky * 0.04, -1.0, 1.0)
	var fast := Input.is_mouse_button_pressed(MOUSE_BUTTON_RIGHT) or Input.is_key_pressed(KEY_SHIFT)
	var go := Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT) or Input.is_key_pressed(KEY_ENTER)
	inp.throttle = (C.FAST_FACTOR if fast else 1.0) if go else 0.0
	inp.advance = go
	inp.advanceFast = fast and go
	if _just(KEY_SPACE):
		inp.launch = true
	if _just(KEY_R):
		inp.restart = true
	if _just(KEY_P):
		inp.pauseToggle = true
	if _just(KEY_E) and (game.status == "title" or game.status == "intro"):
		game.endless = not game.endless
