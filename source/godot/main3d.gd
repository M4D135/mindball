## main3d.gd — RENDU 3D NATIF (cible iOS Forward Mobile/Metal). Fait tourner le CŒUR déterministe
## (Game.step) et place de vrais nœuds 3D aux coordonnées de la projection (DESIGN_DOC §3).
## Couloir 4 parois UNSHADED (flat Amiga, zéro glow/GI) + anneaux + murs (gates, multi-cartes, boss/
## brick) + obstacles (boss/bumper/guillotine/électrique/brique/coin) + power-ups filaires + aimants
## + bille métal + raquette/ennemi cadre + HUD LED. Profondeur correcte : remplissages OPAQUES
## (z-buffer) ; lignes/wireframes TRANSPARENTS par-dessus (accumulés puis émis si non vides).
## Commandes desktop : souris/flèches = raquette · clic gauche/Q = avancer · clic droit/S = boost
## · D = basculer HORIZONTAL/VERTICAL · M = son · 5 = défi quotidien · C = reprendre · N = nouvelle partie au titre.
## Mobile CLASSIC par défaut : 1 doigt vise, 2 avancent, 3 boostent.
## SIMPLE : le doigt maintenu vise et avance, sans mouvement automatique.
extends Node3D

const C := preload("res://core/constants.gd")
const Game := preload("res://core/game.gd")
const Level := preload("res://core/level.gd")
const InputState := preload("res://core/input_state.gd")
const DemoReplay := preload("res://core/demo_replay.gd")
const DemoBot := preload("res://core/demo_bot.gd")
const Hud3D := preload("res://hud3d.gd")
const AudioFx := preload("res://platform/audio.gd")
const MobileControls := preload("res://platform/mobile_controls.gd")
const DesktopControls := preload("res://platform/desktop_controls.gd")
const Accessibility := preload("res://platform/accessibility.gd")
const PerformanceProfile := preload("res://platform/performance_profile.gd")
const Progression := preload("res://core/progression.gd")
const Cosmetics := preload("res://core/cosmetics.gd")
const PerformanceMedals := preload("res://core/performance_medals.gd")
const CampaignMap := preload("res://core/campaign_map.gd")
const Storage := preload("res://platform/storage.gd")
const RunCheckpoint := preload("res://platform/run_checkpoint.gd")
const DailyChallenge := preload("res://platform/daily_challenge.gd")
const RicocheyGameCenter := preload("res://platform/game_center.gd")
const OnboardingFlow := preload("res://platform/onboarding_flow.gd")
const OnboardingMetrics := preload("res://platform/onboarding_metrics.gd")
const LocalTelemetry := preload("res://platform/local_telemetry.gd")
const RicocheyCommerce := preload("res://platform/commerce.gd")
const DemoCompletionFlow := preload("res://platform/demo_completion_flow.gd")
const EditorLevel := preload("res://core/editor_level.gd")
const EpisodeCatalog := preload("res://core/episode_catalog.gd")
const LevelEditorOverlay := preload("res://level_editor.gd")
const Editor3D := preload("res://editor3d.gd")

const S := 0.01
const RING_SPACING := 220.0
const WALL_THICK := 220.0     # ÉPAISSEUR des murs (slab) → les ouvertures deviennent des tunnels
const DRAW := C.DRAW_DISTANCE * 2.35   # RENDU très loin du gameplay → obstacles visibles bien avant l'approche
                                       # (objets lointains sombres/petits), plus de pop-in/clipping qui apparaît.
const TRACKPAD_PULSE_S := 0.55
const WIDE_MIN_HALF_W := 360
const WIDE_MAX_HALF_W := 960
const VIEWPORT_LAYOUT_EPS := 3.0
const VIEWPORT_SETTLE_FRAMES := 4
const OFFICIAL_SAVE_PATH := "user://ricochey_official_levels.json"
const PERSONAL_SAVE_PATH := "user://ricochey_levels.json"
const LOCAL_SETTINGS_PATH := "user://ricochey_local_settings.json"
const RENDER_QUALITY_WEAK := PerformanceProfile.WEAK
const RENDER_QUALITY_STRONG := PerformanceProfile.STRONG
const DEMO_ATTRACT_LEVELS := 20
const ATTRACT_IDLE_MS := 30000
const DEMO_PAD_SPEED := 4200.0
const FIRST_MINUTE_MS := 60000
const ADMIN_PANEL_PATH := "res://admin_panel.gd"
const ADMIN_ACCESS_PATH := "res://platform/admin_access.gd"
const STORE_CAPTURE_EDITOR_PATH := "user://ricochey_store_capture_levels.json"
const STORE_CAPTURE_DAILY_ID := "2026-07-11"
const STORE_CAPTURE_SCENES := ["title", "tunnel", "boost", "daily", "map", "editor", "accessibility"]

var game: Game
var inp: InputState
var demo := false
var _titleSinceMs := -1   # horloge réelle (ms) d'entrée sur le titre oisif → bascule démo à +10s (attract arcade)
var _attract := false     # true = démo lancée par inactivité (vs --demo en ligne de commande)
var _savedEditorPack = null   # pack d'éditeur mis de côté pendant l'attract (qui joue la campagne procédurale)
var _savedInfiniteLives := false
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
var _touchControls := MobileControls.MODE_CLASSIC
var _touchBoostT := 0.0
var _lastTapReleaseMs := -100000
# --- SOURIS DESKTOP (Mac) : la raquette SUIT la souris (Light Corridor original), clic court = lancer ---
var _mousePos := Vector2.INF
var _mouseMs := -100000
var _lmbDown := false
var _lmbMs := 0
var _lmbMoved := 0.0
var _trackpadAdvanceT := 0.0
var _trackpadBoostT := 0.0
var _trackpadHeat := 0.0
var _lastHapticMs := -100000
var _hapticsEnabled := true

var cam: Camera3D
var _env: Environment
var _corridor: MeshInstance3D
var _corridor_mat: ShaderMaterial
var _fills: MeshInstance3D
var _tfills: MeshInstance3D   # fills transparents (fondu near-plane réel)
var _lines: MeshInstance3D
var _fxAdd: MeshInstance3D   # mesh ADDITIF (god-rays, wall-bounce, SSR, flash)
var _aoMesh: MeshInstance3D  # mesh transparent SOMBRE (occlusion ambiante coins)
var _specMesh: MeshInstance3D   # spéculaire bille (additif no_depth_test)
var _shadowMesh: MeshInstance3D   # ombres de contact (blobs sombres sur le sol sous balle/obstacles)
var _paddleMesh: MeshInstance3D    # cadre lumineux fin (outline)
var _paddleGlass: MeshInstance3D   # vitre translucide teintée (on voit le couloir au travers)
var _fillsGeometry: ImmediateMesh
var _transparentGeometry: ImmediateMesh
var _linesGeometry: ImmediateMesh
var _shadowGeometry: ImmediateMesh
var _fxGeometry: ImmediateMesh
var _aoGeometry: ImmediateMesh
var _specGeometry: ImmediateMesh
var _paddleGeometry: ImmediateMesh
var _paddleGlassGeometry: ImmediateMesh
var _ball: MeshInstance3D
var _refProbe: ReflectionProbe   # sonde de réflexion qui suit la bille → reflets du couloir néon
var _probeTick := 0              # throttle de re-capture de la sonde (1 frame sur 5)
var _probeStage := -1            # stage de la balle à la dernière capture → recapture immédiate au changement
var _fpsFlag := false            # --fps : compteur permanent ; sinon visible seulement dans l'éditeur
var _decorFrameCache := {}       # cache de _decor_at par index de stage, vidé chaque frame (2-3 calculs/frame au lieu de ~40)
var _ballMat: StandardMaterial3D # matériau de la bille (look modifié selon le thème)
var _ballMeshNormal: Mesh        # sphère lisse chrome (défaut)
var _ballMeshWeak: Mesh          # sphère allégée pour Web/mobile FLUIDE
var _ballMeshDisco: Mesh         # sphère basse-réso = FACETTES (boule disco)
var _ballcam := false            # mode gros-plan d'inspection de la bille (--ballcam)
var _forceBoostShot := false     # debug/capture : maintient le FOV boost pendant --shot
var _banner: Label3D
var _hud
var audio
var _editor: LevelEditorOverlay
var _editor3d                 # couche 3D live de l'éditeur (gizmos + placement dans le couloir)
var _editorQuitRequested := false
var _adminPanel
var _adminAccess
var _adminActive := false
var _adminSavedFull := false
var _adminSavedEditor := false
var _adminSavedNoAds := false
var _adminSavedProfile: Dictionary = {}
var _adminSavedRunCheckpoint: Dictionary = {}
var _adminSavedCampaignMode := "generated"
var _adminSavedTitleSelection := "episode1"
var _prevStatus := ""
var _officialPack: Dictionary = {}
var _generatedPack: Dictionary = {}
var _personalPack: Dictionary = {}
var _dailyPack: Dictionary = {}
var _dailyId := ""
var _dailyState: Dictionary = {}
var _dailyClockProbeMs := -100000
var _campaignMode := "generated"   # identifiants internes compatibles avec les anciennes sauvegardes
var _titleSelection := "episode1"  # menu public : episode1, episode2, episode3, infinite ou daily
var _editorSlot := "personal"
var _optionsOpen := false
var _dataOptionsOpen := false
var _cosmeticsOpen := false
var _cosmeticsStatus := ""
var _chapterMapOpen := false
var _chapterSelected := 1
var _renderQuality := RENDER_QUALITY_STRONG
var _renderQualityManual := false
var _reducedFx := false
var _colorMode := Accessibility.COLOR_STANDARD
var _hudSize := Accessibility.HUD_NORMAL
var profile: Dictionary = {}
var _runCheckpoint: Dictionary = {}
var _activeRunId := ""
var _lastCheckpointStage := 0
var _runBaselineScore := 0
var _runBaselineWalls := 0
var _runBaselineStage := 1
var _progressionNotice := ""
var _stageMetricStage := 1
var _stageMetricStartTime := 0.0
var _stageMetricHits := 0
var _stageMetricPerfects := 0
var _stageMetricDeaths := 0
var _stageMetricBoosts := 0
var _stageMetricFinalized := false
var _previousBoostInput := false
var _stageRecoveryGain := 0
var _stageRecoveryChapter := false
var _localTelemetry := LocalTelemetry.new()
var _localTelemetryStatus := ""
var _localTelemetryStatusT := 0.0
var _medalToastTitle := ""
var _medalToastDetail := ""
var _medalToastT := 0.0
var commerce: RicocheyCommerce
var game_center: RicocheyGameCenter
var _lastCommerceFull := false
var _lastCommerceEditor := false
var _usingDemoPack := false
var _paywallOpen := false
var _paywallKind := ""
var _paywallMessage := ""
var _demoCompletion := DemoCompletionFlow.new()
var _tutorialOpen := false
var _tutorialMode := false
var _tutorialStep := OnboardingFlow.STEP_LAUNCH
var _tutorialComplete := false
var _tutorialFailed := false
var _tutorialSessionFinished := false
var _tutorialElapsedMs := 0
var _tutorialStepElapsedMs := 0
var _tutorialAimOrigin := Vector2.ZERO
var _onboardingMetrics: Dictionary = {}
var _onboardingSummary := ""
var _firstMinuteActive := false
var _firstMinuteElapsedMs := 0
var _firstMinuteFlags: Dictionary = {}
var _savedCampaignMode := ""      # restauration après la démo attract
var _savedTitleSelection := ""
var _wasEditing := false
var _demoReplay := DemoReplay.new()
var _demoStepped := false
var _uargs: Array = []
var _layoutVp := Vector2.ZERO
var _layoutProbeVp := Vector2.ZERO
var _layoutStableFrames := 0
var _layoutDirty := false
var _layoutMode := "portrait"
var _layoutOverride := ""
var _lastTouchMs := -100000
var _lastTouchPos := Vector2.INF
var _webSiteProbeMs := -100000
var _webSiteOverlayActive := false
var _storeCaptureMode := false
var _storeCaptureScene := ""
var _storeCaptureFrozen := false
var _storeCaptureRehearsal := false

# accumulateurs de géométrie (vidés/remplis chaque frame puis émis si non vides)
var _fv := PackedVector3Array()
var _fc := PackedColorArray()
var _tv := PackedVector3Array()   # fills TRANSPARENTS (fondu near-plane RÉEL — l'alpha est IGNORÉ sur _fills opaque)
var _tc := PackedColorArray()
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
var _loseFlashT := 0.0       # flash DANGER plein cadre à la perte de vie (rouge ou orange assisté)
var _lastShockT := -1.0      # throttle des anneaux de choc (anti-accumulation)
var _shakeT := 0.0           # screen-shake restant
var _camZ := 0.0             # distance caméra (recalculée pour le FOV élargi, garde le plein écran)
var _camXY := Vector2.ZERO   # position latérale lissée de la caméra (se décale vers le trou du prochain mur)
var _boostFov := 0.0         # FOV punch DOUX au boost (smoothing) : sensation de vitesse sans faire bouger les bords
const FOV_WIDEN := 1.15      # champ de vision élargi (demande David « augmente le foc »)
const BOOST_FOV_DEG := 120.0 # boost lisible : FOV total vise au moins 120° sans révéler les bords noirs
const OBSTACLE_NEAR_KEEP_Z := 680.0 # garde les obstacles visibles jusqu'à passer vraiment devant la caméra
var _drawH: float = 0.0             # horizon de rendu EFFECTIF de la frame (ÉTENDU en mode édition)
var _fadeFloor: float = 0.0         # plancher du fade distance (édition : les objets restent lisibles au loin)
var _padHitT := -10.0        # instant du dernier impact raquette (squash & stretch)
var _prevPowerKind := ""     # suivi du power-up pour la couleur du cadre
var _powerColorT := -10.0    # instant du dernier power-up ramassé (flash couleur du cadre)


func windowed_launch_requested(user_args: Array, engine_args: Array = OS.get_cmdline_args()) -> bool:
	return "--windowed" in user_args or "--windowed" in engine_args

func _configure_window_and_world(args: Array) -> bool:
	var old_hw := C.HALF_W
	var old_hh := C.HALF_H
	var os_name := OS.get_name()
	var windowed_requested := windowed_launch_requested(args)
	if os_name in ["macOS", "iOS", "Android"] and not Engine.is_editor_hint() and not windowed_requested and not ("--shot" in args):
		DisplayServer.window_set_mode(DisplayServer.WINDOW_MODE_FULLSCREEN)
	var vp := get_viewport().get_visible_rect().size
	if os_name == "macOS" and DisplayServer.get_screen_count() > 0 and not windowed_requested and not ("--shot" in args):
		var mac_screen := DisplayServer.screen_get_size(DisplayServer.window_get_current_screen())
		if mac_screen.y > 0:
			vp = Vector2(mac_screen)
	var aspect := 16.0 / 9.0
	if vp.y > 0.0:
		aspect = maxf(0.45, vp.x / vp.y)
	var forced := _layoutOverride
	if "--wide" in args:
		forced = "wide"
	elif "--portrait" in args:
		forced = "portrait"
	var wide_layout := aspect >= 1.20
	if forced == "wide":
		wide_layout = true
	elif forced == "portrait":
		wide_layout = false
	if wide_layout:
		C.set_world_mode(false, aspect)
		C.HALF_W = clampi(C.HALF_W, WIDE_MIN_HALF_W, WIDE_MAX_HALF_W)
		_layoutMode = "wide"
	else:
		C.set_world_mode(true, 1.6)
		_layoutMode = "portrait"
	C.PADDLE_W_SCALE = float(C.HALF_W) / 360.0   # compat rendu/anciens helpers ; la collision lit Game.world.
	_layoutVp = vp
	return old_hw != C.HALF_W or old_hh != C.HALF_H

func _load_local_settings() -> void:
	if not FileAccess.file_exists(LOCAL_SETTINGS_PATH):
		return
	var f: FileAccess = FileAccess.open(LOCAL_SETTINGS_PATH, FileAccess.READ)
	if f == null:
		return
	var text := f.get_as_text()
	f.close()
	var parsed: Variant = JSON.parse_string(text)
	if parsed is Dictionary:
		var d: Dictionary = parsed
		if d.has("render_quality"):
			_renderQuality = clampi(int(d.get("render_quality", RENDER_QUALITY_STRONG)), RENDER_QUALITY_WEAK, RENDER_QUALITY_STRONG)
			_renderQualityManual = bool(d.get("render_quality_manual", true))
			_touchControls = MobileControls.mode_from_settings(d)
			_reducedFx = bool(d.get("reduced_fx", false))
		_colorMode = Accessibility.normalize_color_mode(d.get("color_mode", Accessibility.COLOR_STANDARD))
		_hudSize = Accessibility.normalize_hud_size(d.get("hud_size", Accessibility.HUD_NORMAL))
		var saved_layout := String(d.get("layout_override", ""))
		_layoutOverride = saved_layout if saved_layout in ["portrait", "wide"] else ""

func _save_local_settings() -> void:
	var f: FileAccess = FileAccess.open(LOCAL_SETTINGS_PATH, FileAccess.WRITE)
	if f == null:
		return
	f.store_string(JSON.stringify({
		"render_quality": _renderQuality,
		"render_quality_manual": _renderQualityManual,
		"touch_controls": _touchControls,
		"touch_controls_version": MobileControls.SETTINGS_VERSION,
		"reduced_fx": _reducedFx,
		"color_mode": _colorMode,
		"hud_size": _hudSize,
		"layout_override": _layoutOverride,
	}))
	f.close()

func _set_render_quality(q: int, persist := true) -> void:
	_renderQuality = clampi(q, RENDER_QUALITY_WEAK, RENDER_QUALITY_STRONG)
	if persist:
		_renderQualityManual = true
	_apply_render_quality()
	if persist:
		_save_local_settings()

func _set_touch_controls(mode: String, persist := true) -> void:
	_touchControls = MobileControls.normalize_mode(mode)
	_touchBoostT = 0.0
	if persist:
		_save_local_settings()
	_request_hud_refresh()

func _set_reduced_fx(enabled: bool, persist := true) -> void:
	_reducedFx = enabled
	if enabled:
		_shakeT = minf(_shakeT, 0.08)
		_flashT = minf(_flashT, 0.04)
		_loseFlashT = minf(_loseFlashT, 0.10)
		_particles = _particles.slice(maxi(0, _particles.size() - 24))
		_shocks.clear()
	_decorFrameCache.clear()
	_apply_render_quality()
	if persist:
		_save_local_settings()
	_request_hud_refresh()

func _set_color_mode(mode: String, persist := true) -> void:
	_colorMode = Accessibility.normalize_color_mode(mode)
	_decorFrameCache.clear()
	if persist:
		_save_local_settings()
	_request_hud_refresh()

func _set_hud_size(size: String, persist := true) -> void:
	_hudSize = Accessibility.normalize_hud_size(size)
	if persist:
		_save_local_settings()
	_request_hud_refresh()

func _set_sound_enabled(enabled: bool, persist := true) -> void:
	profile["muted"] = not enabled
	if audio != null:
		audio.set_muted(not enabled)
		if game != null:
			audio.set_music_mode(String(game.status))
	if persist and not _adminActive:
		Storage.save_profile(profile)
	_request_hud_refresh()

func _set_haptics_enabled(enabled: bool, persist := true) -> void:
	_hapticsEnabled = enabled
	profile["haptics"] = enabled
	if persist and not _adminActive:
		Storage.save_profile(profile)
	if enabled:
		_haptic("light")
	_request_hud_refresh()


## Achète avec les éclats gagnés en jeu ou équipe un style déjà acquis.
## Le profil est restauré à l'identique si l'écriture atomique échoue.
func select_cosmetic(kind: String, index: int, save_path: String = Storage.PATH) -> bool:
	if not kind in Cosmetics.KINDS:
		_cosmeticsStatus = "STYLE INVALIDE"
		_request_hud_refresh()
		return false
	var data := Cosmetics.skin(kind, index)
	if data.is_empty():
		_cosmeticsStatus = "STYLE INVALIDE"
		_request_hud_refresh()
		return false
	var snapshot := profile.duplicate(true)
	var already_owned := Cosmetics.owned(profile, kind, index)
	if not Progression.buy_or_equip(profile, kind, index):
		_cosmeticsStatus = "%d ECLATS REQUIS" % int(data.get("price", 0))
		_request_hud_refresh()
		return false
	if _adminActive:
		var admin_kind := "BILLE" if kind == Cosmetics.KIND_BALL else "RAQUETTE"
		_cosmeticsStatus = "ADMIN · %s %s EQUIPEE" % [admin_kind, String(data.get("name", "")).to_upper()]
		_haptic("light")
		_request_hud_refresh()
		return true
	if not Storage.save_profile(profile, save_path):
		profile.clear()
		profile.merge(snapshot, true)
		_cosmeticsStatus = "SAUVEGARDE IMPOSSIBLE"
		_request_hud_refresh()
		return false
	var kind_label := "BILLE" if kind == Cosmetics.KIND_BALL else "RAQUETTE"
	_cosmeticsStatus = "%s %s %s" % [kind_label, String(data.get("name", "")).to_upper(), "EQUIPEE" if already_owned else "ACHETEE"]
	_haptic("light" if already_owned else "medium")
	_request_hud_refresh()
	return true


func _save_onboarding_metrics() -> void:
	_onboardingMetrics = OnboardingMetrics.normalize(_onboardingMetrics)
	_onboardingSummary = OnboardingMetrics.summary(_onboardingMetrics)
	OnboardingMetrics.save(_onboardingMetrics)

func _begin_tutorial_tracking() -> void:
	_tutorialStep = OnboardingFlow.STEP_LAUNCH
	_tutorialComplete = false
	_tutorialFailed = false
	_tutorialSessionFinished = false
	_tutorialElapsedMs = 0
	_tutorialStepElapsedMs = 0
	_tutorialAimOrigin = Vector2(inp.paddleX, inp.paddleY) if inp != null else Vector2.ZERO
	_onboardingMetrics = OnboardingMetrics.tutorial_started(_onboardingMetrics)
	_onboardingMetrics = OnboardingMetrics.tutorial_step_started(_onboardingMetrics, _tutorialStep)
	_save_onboarding_metrics()

func _finish_tutorial_tracking(outcome: String, show_failure := false) -> void:
	if _tutorialSessionFinished:
		return
	_onboardingMetrics = OnboardingMetrics.tutorial_finished(_onboardingMetrics, outcome, _tutorialElapsedMs)
	_tutorialSessionFinished = true
	_tutorialFailed = show_failure and outcome != "completed"
	_save_onboarding_metrics()
	_request_hud_refresh()

func _consume_tutorial_signal(event_name := "", boost_active := false) -> void:
	if not _tutorialMode or _tutorialComplete or _tutorialFailed or _tutorialSessionFinished:
		return
	var next := OnboardingFlow.next_step(_tutorialStep, event_name, boost_active)
	if next == _tutorialStep:
		return
	_onboardingMetrics = OnboardingMetrics.tutorial_step_completed(
		_onboardingMetrics,
		_tutorialStep,
		_tutorialStepElapsedMs
	)
	_tutorialStep = next
	if _tutorialStep >= OnboardingFlow.STEP_COMPLETE:
		_tutorialComplete = true
		_finish_tutorial_tracking("completed")
		if game != null and String(game.status) in ["ready", "playing"]:
			game.status = "paused"
	else:
		_tutorialStepElapsedMs = 0
		if _tutorialStep == OnboardingFlow.STEP_AIM and inp != null:
			_tutorialAimOrigin = Vector2(inp.paddleX, inp.paddleY)
		_onboardingMetrics = OnboardingMetrics.tutorial_step_started(_onboardingMetrics, _tutorialStep)
		_save_onboarding_metrics()
	_request_hud_refresh()

func _begin_first_minute_tracking() -> void:
	if _firstMinuteActive:
		_finish_first_minute_tracking("quit")
	_firstMinuteActive = true
	_firstMinuteElapsedMs = 0
	_firstMinuteFlags = {"launch": false, "first_gate": false, "boost": false, "loss": false}
	_onboardingMetrics = OnboardingMetrics.first_minute_started(_onboardingMetrics)
	_save_onboarding_metrics()

func _record_first_minute_event(event_name: String) -> void:
	if not _firstMinuteActive or bool(_firstMinuteFlags.get(event_name, false)):
		return
	if _firstMinuteElapsedMs > FIRST_MINUTE_MS:
		return
	_firstMinuteFlags[event_name] = true
	_onboardingMetrics = OnboardingMetrics.first_minute_event(_onboardingMetrics, event_name)
	_save_onboarding_metrics()

func _finish_first_minute_tracking(outcome: String) -> void:
	if not _firstMinuteActive:
		return
	var elapsed := clampi(_firstMinuteElapsedMs, 0, FIRST_MINUTE_MS)
	_onboardingMetrics = OnboardingMetrics.first_minute_finished(_onboardingMetrics, outcome, elapsed)
	_firstMinuteActive = false
	_save_onboarding_metrics()

func _track_onboarding_frame(events: Array, dt: float) -> void:
	var frame_ms := maxi(0, int(round(clampf(dt, 0.0, 0.25) * 1000.0)))
	if _tutorialMode and not _tutorialSessionFinished:
		_tutorialElapsedMs += frame_ms
		_tutorialStepElapsedMs += frame_ms
	if _firstMinuteActive:
		_firstMinuteElapsedMs += frame_ms
	for ev in events:
		var event_name := String(ev.get("type", ""))
		_consume_tutorial_signal(event_name, false)
		match event_name:
			"launch":
				_record_first_minute_event("launch")
			"cleared":
				_record_first_minute_event("first_gate")
			"lose":
				_record_first_minute_event("loss")
	if _tutorialMode and _tutorialStep == OnboardingFlow.STEP_AIM and inp != null:
		var aim_now := Vector2(inp.paddleX, inp.paddleY)
		if aim_now.distance_to(_tutorialAimOrigin) >= 0.22:
			_consume_tutorial_signal("aim", false)
	if inp != null and inp.advanceFast:
		_consume_tutorial_signal("", true)
		_record_first_minute_event("boost")
	if _firstMinuteActive and _firstMinuteElapsedMs >= FIRST_MINUTE_MS:
		_finish_first_minute_tracking("survived")

func _reset_onboarding_input() -> void:
	inp.advance = false
	inp.advanceFast = false
	inp.throttle = 0.0
	inp.launch = false
	inp.restart = false
	inp.pauseToggle = false
	inp.quit = false
	inp.menuStart = 0

func _exit_tutorial_to_title() -> void:
	if _tutorialMode and not _tutorialSessionFinished:
		_finish_tutorial_tracking("abandoned")
	_tutorialMode = false
	_tutorialOpen = false
	_tutorialComplete = false
	_tutorialFailed = false
	_set_campaign_mode("generated")
	game.status = "title"
	game.events.clear()
	_reset_onboarding_input()
	_titleSinceMs = Time.get_ticks_msec()

func _apply_quality_args() -> void:
	if "--quality-weak" in _uargs or "--pc-faible" in _uargs:
		_renderQuality = RENDER_QUALITY_WEAK
		_renderQualityManual = true
	elif "--quality-strong" in _uargs or "--pc-costaud" in _uargs:
		_renderQuality = RENDER_QUALITY_STRONG
		_renderQualityManual = true
	if "--color-assist" in _uargs or "--daltonien" in _uargs:
		_colorMode = Accessibility.COLOR_ASSIST
	elif "--color-standard" in _uargs:
		_colorMode = Accessibility.COLOR_STANDARD
	if "--hud-large" in _uargs:
		_hudSize = Accessibility.HUD_LARGE
	elif "--hud-normal" in _uargs:
		_hudSize = Accessibility.HUD_NORMAL

func _os_string(method: String) -> String:
	if OS.has_method(method):
		var value: Variant = OS.call(method)
		return str(value)
	return ""

func _auto_render_quality() -> int:
	var os_name := OS.get_name()
	var is_web := OS.has_feature("web")
	var profile := (_os_string("get_model_name") + " " + _os_string("get_processor_name")).to_lower()
	var touch_web := is_web and (_web_touch_capable() or _web_touch_forced())
	return PerformanceProfile.choose(os_name, is_web, touch_web, profile)

func _apply_render_quality() -> void:
	var vp := get_viewport()
	if vp == null:
		return
	vp.screen_space_aa = Viewport.SCREEN_SPACE_AA_DISABLED
	vp.use_taa = false
	vp.scaling_3d_mode = Viewport.SCALING_3D_MODE_BILINEAR
	if _renderQuality == RENDER_QUALITY_WEAK:
		vp.msaa_3d = Viewport.MSAA_DISABLED
		vp.scaling_3d_scale = 0.62
		if _env != null:
			_env.glow_enabled = true
			_env.glow_intensity = 0.30
			_env.glow_strength = 0.52
			_env.glow_bloom = 0.032
			for i in range(7):
				_env.set_glow_level(i, 0.68 if (i >= 1 and i <= 2) else 0.0)
	else:
		vp.msaa_3d = Viewport.MSAA_4X
		vp.scaling_3d_scale = 1.0
		if _env != null:
			_env.glow_enabled = true
			_env.glow_intensity = 0.65
			_env.glow_strength = 1.0
			_env.glow_bloom = 0.08
			for i in range(7):
				_env.set_glow_level(i, 1.0 if (i >= 1 and i <= 4) else 0.0)
	if _reducedFx and _env != null:
		_env.glow_intensity = minf(_env.glow_intensity, 0.28)
		_env.glow_strength = minf(_env.glow_strength, 0.48)
		_env.glow_bloom = minf(_env.glow_bloom, 0.025)

func _render_depth() -> float:
	return DRAW * (0.64 if _renderQuality == RENDER_QUALITY_WEAK else 1.0)

func _web_touch_capable() -> bool:
	if not OS.has_feature("web"):
		return false
	var touch_capable = JavaScriptBridge.eval("navigator.maxTouchPoints > 0 || ('ontouchstart' in window)", true)
	return bool(touch_capable)

func _web_touch_forced() -> bool:
	if not OS.has_feature("web"):
		return false
	var forced = JavaScriptBridge.eval("new URLSearchParams(window.location.search).get('touch') === '1'", true)
	return bool(forced)

func _web_mobile_device() -> bool:
	if not OS.has_feature("web"):
		return false
	if _web_touch_forced():
		return true
	var mobile = JavaScriptBridge.eval(
		"/(Android|webOS|iPhone|iPad|iPod|Mobile)/i.test(navigator.userAgent)" \
		+ " || (navigator.platform === 'MacIntel' && navigator.maxTouchPoints > 1)",
		true
	)
	return bool(mobile)

func _web_tutorial_requested() -> bool:
	if not OS.has_feature("web"):
		return false
	var requested = JavaScriptBridge.eval("new URLSearchParams(window.location.search).get('tutorial') === '1'", true)
	return bool(requested)

func _web_map_requested() -> bool:
	if not OS.has_feature("web"):
		return false
	var requested = JavaScriptBridge.eval("new URLSearchParams(window.location.search).get('map') === '1'", true)
	return bool(requested)

func _web_options_requested() -> bool:
	if not OS.has_feature("web"):
		return false
	var requested = JavaScriptBridge.eval("new URLSearchParams(window.location.search).get('options') === '1'", true)
	return bool(requested)

func _web_recovery_requested() -> bool:
	if not OS.has_feature("web"):
		return false
	var requested = JavaScriptBridge.eval("new URLSearchParams(window.location.search).get('recovery') === '1'", true)
	return bool(requested)

func _web_site_overlay_active() -> bool:
	if not OS.has_feature("web"):
		return false
	var now := Time.get_ticks_msec()
	if now - _webSiteProbeMs >= 250:
		_webSiteProbeMs = now
		_webSiteOverlayActive = bool(JavaScriptBridge.eval("document.getElementById('ricochey-site') !== null", true))
	return _webSiteOverlayActive

func _requested_store_capture_scene(args: Array) -> String:
	if not OS.is_debug_build() or not "--store-capture" in args:
		return ""
	for arg in args:
		var value := String(arg)
		if value.begins_with("--store-shot="):
			var scene := value.substr(13).strip_edges().to_lower()
			return scene if scene in STORE_CAPTURE_SCENES else ""
	return ""

func _cleanup_store_capture_files() -> void:
	if not _storeCaptureMode:
		return
	for suffix in ["", ".tmp", ".bak"]:
		var path: String = STORE_CAPTURE_EDITOR_PATH + String(suffix)
		if FileAccess.file_exists(path):
			DirAccess.remove_absolute(ProjectSettings.globalize_path(path))

func _exit_tree() -> void:
	_cleanup_store_capture_files()

func _ready() -> void:
	_uargs = _runtime_setup_args(OS.get_cmdline_user_args())
	_storeCaptureScene = _requested_store_capture_scene(_uargs)
	_storeCaptureMode = _storeCaptureScene != ""
	_storeCaptureRehearsal = _storeCaptureMode and "--capture-rehearsal" in _uargs
	if "--store-capture" in _uargs and not _storeCaptureMode:
		push_warning("Capture boutique refusée : build Debug et scène autorisée requis.")
	if not _storeCaptureMode:
		_load_local_settings()
	profile = Progression.default_profile() if _storeCaptureMode else Storage.load_profile()
	_hapticsEnabled = bool(profile.get("haptics", true))
	_runCheckpoint = {} if _storeCaptureMode else RunCheckpoint.load()
	_onboardingMetrics = OnboardingMetrics.default_data() if _storeCaptureMode else OnboardingMetrics.load()
	_onboardingSummary = OnboardingMetrics.summary(_onboardingMetrics)
	if not _storeCaptureMode:
		_localTelemetry.load()
	_configure_window_and_world(_uargs)
	_touchMode = OS.get_name() in ["iOS", "Android"] or "--touch-ui" in _uargs \
		or _web_touch_capable() or _web_touch_forced()
	_apply_quality_args()
	if not _renderQualityManual:
		_renderQuality = _auto_render_quality()
	if get_viewport() != null and not get_viewport().size_changed.is_connected(_queue_viewport_layout_refresh):
		get_viewport().size_changed.connect(_queue_viewport_layout_refresh)
	game = Game.new()
	game.set_world_size(float(C.HALF_W), float(C.HALF_H))   # physique alignée sur le tunnel réellement affiché
	game.set_seed("RICOCHEY")
	game.difficulty = int(profile.get("difficulty", 1))
	game.enableMultiWalls = true
	game.enableEnemyPaddle = true
	game.status = "title"
	inp = InputState.new()
	commerce = RicocheyCommerce.new()
	if not _storeCaptureMode:
		commerce.setup(_uargs)
	_lastCommerceFull = commerce.has_full_game()
	_lastCommerceEditor = commerce.has_level_editor()
	commerce.changed.connect(_on_commerce_changed)
	game_center = RicocheyGameCenter.new()
	game_center.changed.connect(_request_hud_refresh)
	if not _storeCaptureMode:
		game_center.setup()
	_build_environment()
	_build_camera()
	_build_dynamic()
	_build_ball()
	_build_hud()
	_build_editor()
	_build_admin()
	_generatedPack = EpisodeCatalog.pack("episode1")
	_officialPack = _ensure_pack_min_levels(EditorLevel.default_pack(50), "Ricochey Episode Draft", 50) if _storeCaptureMode else _load_slot_pack(OFFICIAL_SAVE_PATH, "Ricochey Episode Draft", 50)
	_personalPack = _ensure_pack_min_levels(EditorLevel.default_pack(1), "Ricochey player levels", 1) if _storeCaptureMode else _load_slot_pack(PERSONAL_SAVE_PATH, "Ricochey player levels")
	_dailyId = STORE_CAPTURE_DAILY_ID if _storeCaptureRehearsal else DailyChallenge.current_id()
	_dailyPack = DailyChallenge.build_pack(_generatedPack, _dailyId)
	_dailyState = DailyChallenge.default_state() if _storeCaptureMode else DailyChallenge.load_state()
	_set_campaign_mode("generated")
	_prepare_run_checkpoint()
	# Qualite originale par defaut; l'option PC FAIBLE baisse legerement le coût sans casser le look.
	_apply_render_quality()
	audio = AudioFx.new()
	add_child(audio)
	audio.set_muted(bool(profile.get("muted", false)))
	audio.set_music_mode(game.status)   # musique titre
	_prevStatus = game.status
	if "--editor" in _uargs and _editor != null:
		_editor.toggle()
	if "--ballcam" in _uargs:
		_ballcam = true
	if "--fps" in _uargs:
		_fpsFlag = true   # compteur fps permanent (vert ≥58, orange sinon)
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
			_begin_demo_session(false, _startZ)
		elif forceTitleShot:
			game.status = "title"
			demo = false
		if "--tutorial" in _uargs or "--tutorial-screen" in _uargs:
			game.status = "title"
			demo = false
			_tutorialOpen = true
		if "--options-screen" in _uargs:
			game.status = "title"
			demo = false
			_optionsOpen = true
	if "--medal-screen" in _uargs:
		demo = false
		_attract = false
		_set_campaign_mode("generated")
		game.start_game(1, C.STAGE_SPAN)
		_medalToastTitle = "MEDAILLES STAGE 1  +8"
		_medalToastDetail = "TEMPS OR  ·  PRECISION ARGENT  ·  RICOCHETS OR"
		_medalToastT = 999.0
	if "--recovery-screen" in _uargs:
		demo = false
		_attract = false
		_set_campaign_mode("generated")
		game.start_game(1, game.editor_level_base(4))
		game.lives = C.START_LIVES
		_medalToastTitle = "CHAPITRE 2  ·  VIES RESTAUREES"
		_medalToastDetail = "TEMPS ARGENT  ·  PRECISION BRONZE  ·  RICOCHETS OR"
		_medalToastT = 999.0
	if "--chapter-map-screen" in _uargs:
		demo = false
		_attract = false
		game.status = "title"
		profile["bestStage"] = 18
		profile["bestCompletedStage"] = 18
		var qa_records: Dictionary = profile.get("stageMedals", {})
		for stage in range(1, 19):
			var time_rank := 3 if stage % 3 != 0 else 2
			var precision_rank := 3 if stage % 4 == 0 else (2 if stage % 2 == 0 else 1)
			var rebound_rank := 3 if stage % 5 == 0 else 2
			qa_records[PerformanceMedals.record_key("generated", stage)] = PerformanceMedals.pack(time_rank, precision_rank, rebound_rank)
		profile["stageMedals"] = qa_records
		_set_campaign_mode("generated")
		_chapterSelected = 5
		_chapterMapOpen = true
		_request_hud_refresh()
	if _web_tutorial_requested():
		game.status = "title"
		demo = false
		_tutorialOpen = true
		_titleSinceMs = Time.get_ticks_msec()
	if _web_map_requested():
		game.status = "title"
		demo = false
		_open_chapter_map()
	if _web_options_requested():
		game.status = "title"
		demo = false
		_optionsOpen = true
		_titleSinceMs = Time.get_ticks_msec()
		_request_hud_refresh()
	if _web_recovery_requested():
		demo = false
		_attract = false
		_set_campaign_mode("generated")
		game.start_game(1, game.editor_level_base(4))
		game.lives = C.START_LIVES
		_medalToastTitle = "CHAPITRE 2  ·  VIES RESTAUREES"
		_medalToastDetail = "TEMPS ARGENT  ·  PRECISION BRONZE  ·  RICOCHETS OR"
		_medalToastT = 999.0
	_configure_store_capture_scene()
	if "--shot" in _uargs:
		_shot_capture()
	if "--record" in _uargs:        # enregistre une suite de frames de la démo → GIF/vidéo (sans triche)
		if "--proc" in _uargs:      # campagne PROCÉDURALE (comme l'attract) au lieu du pack éditeur
			game.clear_editor_pack()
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
	if "--editor-shot" in OS.get_cmdline_user_args() and _editor != null:   # DEBUG : éditeur ouvert, cube sélectionné (inspecteur)
		if not _editor.active:
			_editor.toggle()
		var EL2 := load("res://core/editor_level.gd")
		_editor.pack = EL2.normalize_pack({"levels": [{
			"obstacles": [{"id": "o1", "z": 900.0, "x": 0.0, "y": 0.0, "w": 300.0, "h": 240.0, "d": 200.0, "cube": true, "color": "ff5f46"}],
			"gates": [{"id": "g1", "z": 1900.0, "holes": [{"x": 0.0, "y": 0.0, "w": 260.0, "h": 260.0}]}],
			"magnets": [{"id": "m1", "z": 620.0, "side": 1, "zr": 400.0, "strength": 900.0}],
		}]})
		_editor._apply_pack()
		_editor._tool = "select"
		if "--hole-shot" in OS.get_cmdline_user_args():   # variante : panneau OUVERTURE dédié
			_editor.set_selection(0, "gate", "g1")
			_editor.set_hole_sel(0)
		else:
			_editor.set_selection(0, "obstacle", "o1")
		game.playerZ = 80.0
		_editor._refresh_all()
		for _i in range(4):
			await RenderingServer.frame_post_draw
	if "--magnet-shot" in OS.get_cmdline_user_args():   # DEBUG : aimants fer-à-cheval rendus EN JEU (2 parois)
		var EL3 := load("res://core/editor_level.gd")
		game.set_editor_pack(EL3.normalize_pack({"levels": [{
			"magnets": [
				{"id": "m1", "z": 620.0, "side": 1, "zr": 400.0, "strength": 900.0},
				{"id": "m2", "z": 820.0, "side": 3, "zr": 400.0, "strength": 900.0, "size": 1.5, "thick": 90.0},
				{"id": "m3", "z": 1050.0, "side": 3, "x": 0.0, "y": 100.0, "rx": 90.0, "rz": 0.0, "zr": 400.0, "strength": 900.0, "size": 1.2, "thick": 60.0},
			],
			"finishes": [{"id": "f1", "z": 1900.0}],
			"gates": [{"id": "gs", "z": 1200.0, "thick": 160.0, "holes": [
				{"x": -220.0, "y": -240.0, "w": 260.0, "h": 260.0, "shape": "round"},
				{"x": 180.0, "y": -240.0, "w": 260.0, "h": 280.0, "shape": "triangle", "rot": 180.0},
				{"x": 200.0, "y": 300.0, "w": 300.0, "h": 120.0, "shape": "rect", "rot": 35.0},
				{"x": 0.0, "y": 260.0, "w": 280.0, "h": 260.0, "shape": "losange"},
			]}],
			"obstacles": [
				{"id": "o1", "z": 1500.0, "x": -120.0, "y": 120.0, "w": 380.0, "h": 300.0, "d": 120.0, "rx": 40.0, "ry": 25.0, "color": "ff8a2a"},
				{"id": "s1", "z": 2100.0, "x": -220.0, "y": -200.0, "w": 260.0, "h": 260.0, "d": 260.0, "shape": "sphere", "color": "3fd0ff"},
				{"id": "s2", "z": 2100.0, "x": 160.0, "y": -220.0, "w": 220.0, "h": 220.0, "d": 300.0, "shape": "cone", "color": "ffd23f"},
				{"id": "s3", "z": 2600.0, "x": -180.0, "y": 240.0, "w": 220.0, "h": 220.0, "d": 300.0, "shape": "cylinder", "rx": 35.0, "color": "b06cff"},
				{"id": "s4", "z": 2600.0, "x": 200.0, "y": 260.0, "w": 260.0, "h": 260.0, "d": 280.0, "shape": "pyramid", "color": "5fff8a"},
			],
		}]}))
		demo = false
		game.start_game(1, 0.0)
		game.playerZ = 80.0
		await RenderingServer.frame_post_draw
	if "--proc-shot" in OS.get_cmdline_user_args():   # DEBUG : campagne PROCÉDURALE (ignore le pack éditeur)
		demo = false
		game.clear_editor_pack()
		var pz := 12900.0
		for a2 in OS.get_cmdline_user_args():
			if a2.begins_with("--shotz="):
				pz = a2.substr(8).to_float()
		game.start_game(1, pz)
		for b in game.balls:
			b.stuck = false; b.vz = maxf(b.vz, 300.0); b.x = 220.0; b.y = 300.0
		await RenderingServer.frame_post_draw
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

func _queue_viewport_layout_refresh() -> void:
	_layoutDirty = true
	_layoutProbeVp = Vector2.ZERO
	_layoutStableFrames = 0

func _vp_close(a: Vector2, b: Vector2, eps := VIEWPORT_LAYOUT_EPS) -> bool:
	return absf(a.x - b.x) < eps and absf(a.y - b.y) < eps

func _refresh_viewport_layout() -> void:
	var vp := get_viewport().get_visible_rect().size
	if vp.x <= 0.0 or vp.y <= 0.0:
		return
	if _layoutVp != Vector2.ZERO and _vp_close(vp, _layoutVp) and not _layoutDirty:
		return
	if _layoutProbeVp == Vector2.ZERO or not _vp_close(vp, _layoutProbeVp, 1.0):
		_layoutProbeVp = vp
		_layoutStableFrames = 0
		return
	_layoutStableFrames += 1
	if _layoutStableFrames < VIEWPORT_SETTLE_FRAMES:
		return
	var old_vp := _layoutVp
	var world_changed := _configure_window_and_world(_uargs)
	var viewport_changed := old_vp == Vector2.ZERO or not _vp_close(vp, old_vp)
	_layoutDirty = false
	_layoutProbeVp = Vector2.ZERO
	_layoutStableFrames = 0
	if game != null:
		if world_changed:
			game.set_world_size(float(C.HALF_W), float(C.HALF_H))
			game.rebuild_field()
		elif viewport_changed:
			game.set_world_size(float(C.HALF_W), float(C.HALF_H))
	if _corridor != null:
		_build_corridor()
	if cam != null:
		cam.keep_aspect = Camera3D.KEEP_HEIGHT
		cam.far = _camZ + (C.FOCAL + _render_depth()) * S * 1.5
	if _refProbe != null:
		_refProbe.size = Vector3(float(C.HALF_W) * 2.0 * S * 1.05, float(C.HALF_H) * 2.0 * S * 1.05, 20.0)
		_refProbe.update_mode = ReflectionProbe.UPDATE_ONCE

func _layout_toggle_allowed() -> bool:
	var os_name := OS.get_name()
	return OS.has_feature("web") or (os_name in ["macOS", "Windows", "Linux", "FreeBSD", "NetBSD", "OpenBSD", "BSD"])

func _layout_switch_visible() -> bool:
	if not _layout_toggle_allowed():
		return false
	# Sur téléphone/tablette, le viewport pilote automatiquement portrait/paysage.
	# Un PC tactile reste desktop : il conserve donc le sélecteur manuel.
	return not (OS.has_feature("web") and _web_mobile_device())

func _clamp_play_positions() -> void:
	if game == null:
		return
	var lim_x := maxf(0.0, float(C.HALF_W) - game.paddle.eff_hw())
	var lim_y := maxf(0.0, float(C.HALF_H) - game.paddle.eff_hh())
	game.paddle.x = clampf(game.paddle.x, -lim_x, lim_x)
	game.paddle.y = clampf(game.paddle.y, -lim_y, lim_y)
	for b in game.balls:
		b.x = clampf(b.x, -float(C.HALF_W) + float(C.BALL_R), float(C.HALF_W) - float(C.BALL_R))
		b.y = clampf(b.y, -float(C.HALF_H) + float(C.BALL_R), float(C.HALF_H) - float(C.BALL_R))

func _apply_layout_now() -> void:
	_configure_window_and_world(_uargs)
	if game != null:
		game.set_world_size(float(C.HALF_W), float(C.HALF_H))
		_clamp_play_positions()
		game.rebuild_field()
	if _corridor != null:
		_build_corridor()
	if cam != null:
		cam.keep_aspect = Camera3D.KEEP_HEIGHT
		cam.far = _camZ + (C.FOCAL + _render_depth()) * S * 1.5
	if _refProbe != null:
		_refProbe.size = Vector3(float(C.HALF_W) * 2.0 * S * 1.05, float(C.HALF_H) * 2.0 * S * 1.05, 20.0)
		_refProbe.update_mode = ReflectionProbe.UPDATE_ONCE
	_request_hud_refresh()

func _toggle_layout_mode() -> void:
	if not _layout_toggle_allowed():
		return
	_layoutOverride = "portrait" if _layoutMode == "wide" else "wide"
	_layoutDirty = false
	_layoutProbeVp = Vector2.ZERO
	_layoutStableFrames = 0
	_save_local_settings()
	_apply_layout_now()

# --------------------------------------------------------------- SETUP
func _build_environment() -> void:
	var env := Environment.new()
	# SKY procédural sombre coloré = base de réflexion GRATUITE pour le chrome (sinon centre noir).
	# Toutes composantes < 1.0 → ne déclenche PAS le glow (seuil 1.0), le fond reste un void noir.
	var skymat := ProceduralSkyMaterial.new()
	# CIEL NEUTRE (gris) : il ne sert que de reflet de SECOURS — un ciel bleu/magenta teintait la
	# boule hors décor (« boule violette en décor jaune »). Les couleurs viennent de la SONDE locale.
	skymat.sky_top_color = Color(0.30, 0.31, 0.34)
	skymat.sky_horizon_color = Color(0.42, 0.42, 0.45)
	skymat.ground_bottom_color = Color(0.05, 0.05, 0.06)
	skymat.ground_horizon_color = Color(0.21, 0.21, 0.23)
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
	env.glow_intensity = 0.65        # GLOW/BLOOM néon desktop/mobile natif.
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
	cam.far = _camZ + (C.FOCAL + _render_depth()) * S * 1.5
	add_child(cam)

func _corridor_shader() -> Shader:
	var sh := Shader.new()
	sh.code = "shader_type spatial;\nrender_mode unshaded, cull_disabled;\nuniform vec3 theme : source_color = vec3(1.0);\nvoid fragment() { ALBEDO = COLOR.rgb * theme; }\n"
	return sh

func _build_corridor() -> void:
	if _corridor_mat == null:
		_corridor_mat = ShaderMaterial.new()
		_corridor_mat.shader = _corridor_shader()
	if _corridor == null:
		_corridor = MeshInstance3D.new()
		_corridor.material_override = _corridor_mat
		add_child(_corridor)
	var hw := C.HALF_W * S
	var hh := C.HALF_H * S
	var depth := _render_depth() * S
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
	_fillsGeometry = ImmediateMesh.new()
	_fills.mesh = _fillsGeometry
	_fills.material_override = _unshaded_vc(false)
	add_child(_fills)
	_tfills = MeshInstance3D.new()
	_transparentGeometry = ImmediateMesh.new()
	_tfills.mesh = _transparentGeometry
	_tfills.material_override = _unshaded_vc(true)   # fills qui FONDENT (murs/cubes franchis)
	add_child(_tfills)
	_lines = MeshInstance3D.new()
	_linesGeometry = ImmediateMesh.new()
	_lines.mesh = _linesGeometry
	_lines.material_override = _unshaded_vc(true)
	add_child(_lines)
	_shadowMesh = MeshInstance3D.new()
	_shadowGeometry = ImmediateMesh.new()
	_shadowMesh.mesh = _shadowGeometry
	_shadowMesh.material_override = _unshaded_vc(true)   # transparent → ombres douces, occultées par les murs
	add_child(_shadowMesh)
	# MESH ADDITIF (BLEND_ADD) : vrais glows néon qui AJOUTENT de la lumière (god-rays, wall-bounce, SSR, flash).
	_fxAdd = MeshInstance3D.new()
	_fxGeometry = ImmediateMesh.new()
	_fxAdd.mesh = _fxGeometry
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
	_aoGeometry = ImmediateMesh.new()
	_aoMesh.mesh = _aoGeometry
	_aoMesh.material_override = _unshaded_vc(true)   # alpha transparent (assombrit les coins)
	add_child(_aoMesh)
	_specMesh = MeshInstance3D.new()
	_specGeometry = ImmediateMesh.new()
	_specMesh.mesh = _specGeometry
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
	# RAQUETTE-VITRE : pane très transparente. Pas de réfraction écran ici : sur iOS/Metal elle peut avaler
	# les transparents déjà dessinés derrière (fissures de briques, particules de casse).
	_paddleGlass = MeshInstance3D.new()
	_paddleGlassGeometry = ImmediateMesh.new()
	_paddleGlass.mesh = _paddleGlassGeometry
	var gm := StandardMaterial3D.new()
	gm.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	gm.albedo_color = Color(0.55, 0.72, 0.95, 0.07)     # verre CLAIR : on voit net les effets cassés à travers
	gm.metallic = 0.0
	gm.specular_mode = BaseMaterial3D.SPECULAR_DISABLED # PAS de reflet spéculaire → fini la LUEUR BLANCHE (glint du ciel) dans le coin
	gm.roughness = 0.85
	gm.rim_enabled = false
	gm.refraction_enabled = false
	gm.cull_mode = BaseMaterial3D.CULL_DISABLED
	gm.no_depth_test = true                             # toujours visible (jamais masquée par cadre/parois)
	gm.depth_draw_mode = BaseMaterial3D.DEPTH_DRAW_DISABLED
	_paddleGlass.material_override = gm
	add_child(_paddleGlass)
	# RAQUETTE : matériau UNSHADED + no_depth_test → dessinée TOUJOURS au-dessus (jamais masquée).
	# ALPHA activé → reflets de vitre translucides + éclairs électriques qui glow par-dessus le cadre.
	_paddleMesh = MeshInstance3D.new()
	_paddleGeometry = ImmediateMesh.new()
	_paddleMesh.mesh = _paddleGeometry
	var pm := StandardMaterial3D.new()
	pm.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	pm.vertex_color_use_as_albedo = true
	pm.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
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
	var wm := SphereMesh.new()
	wm.radius = C.BALL_R * S
	wm.height = C.BALL_R * S * 2.0
	wm.radial_segments = 32
	wm.rings = 16
	_ballMeshWeak = wm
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
	mat.roughness = 0.0
	mat.rim_enabled = false        # contour propre comme une vraie boule miroir
	mat.emission_enabled = false   # pur miroir : aucune lueur qui salirait le reflet
	_ballMat = mat
	_ball.material_override = mat   # material_override → marche aussi après swap de mesh (disco)
	add_child(_ball)
	# SONDE DE RÉFLEXION qui suit la bille : capture le couloir néon autour d'elle → reflets chromés
	# réels (sinon le métal ne reflète que le fond noir = blob terne). interior = on est dans un tunnel.
	_refProbe = ReflectionProbe.new()
	_refProbe.update_mode = ReflectionProbe.UPDATE_ONCE   # re-capture THROTTLÉE (cf _update_ball) : ALWAYS = 6 faces/frame, trop cher mobile
	_refProbe.interior = true
	_refProbe.box_projection = true
	_refProbe.intensity = 1.0
	_refProbe.size = Vector3(float(C.HALF_W) * 2.0 * S * 1.05, float(C.HALF_H) * 2.0 * S * 1.05, 20.0)
	add_child(_refProbe)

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

func _build_editor() -> void:
	var layer := CanvasLayer.new()
	layer.layer = 20
	add_child(layer)
	_editor = LevelEditorOverlay.new()
	if _storeCaptureMode:
		_editor.save_path = STORE_CAPTURE_EDITOR_PATH
		_editor.slot_title = "Ricochey store capture"
		_editor.slot_min_levels = 1
	layer.add_child(_editor)
	_editor.setup(game)
	_editor.pack_changed.connect(func(pack):
		if _editorSlot == "official":
			_officialPack = EditorLevel.normalize_pack(pack)
		elif _editorSlot == "personal":
			_personalPack = EditorLevel.normalize_pack(pack)
		if _editor != null and (_editor.active or _campaignMode == _editorSlot):
			game.set_editor_pack(pack)
	)
	_editor.quit_requested.connect(func(): _editorQuitRequested = true)
	# COUCHE 3D LIVE : gizmos (plan de construction, sélection) + placement au tap DANS le couloir.
	_editor3d = Editor3D.new()
	add_child(_editor3d)
	_editor3d.setup(self, _editor)

func _build_admin() -> void:
	var local_web_request := _web_local_admin_requested()
	var web_runtime := OS.has_feature("web")
	var admin_feature := OS.has_feature("admin_tools")
	var runtime_requested := (web_runtime and local_web_request and admin_feature) \
		or (not web_runtime and OS.is_debug_build())
	if not runtime_requested:
		return
	if not ResourceLoader.exists(ADMIN_ACCESS_PATH) or not ResourceLoader.exists(ADMIN_PANEL_PATH):
		return
	_adminAccess = load(ADMIN_ACCESS_PATH)
	var panel_script = load(ADMIN_PANEL_PATH)
	if _adminAccess == null or panel_script == null:
		return
	if not _adminAccess.runtime_allowed(OS.is_debug_build(), web_runtime, local_web_request, admin_feature):
		return
	var layer := CanvasLayer.new()
	layer.layer = 50
	add_child(layer)
	_adminPanel = panel_script.new()
	layer.add_child(_adminPanel)
	_adminPanel.code_submitted.connect(_admin_submit_code)
	_adminPanel.test_stage_requested.connect(_admin_test_stage)
	_adminPanel.edit_requested.connect(_admin_open_editor)
	_adminPanel.infinite_lives_changed.connect(_admin_set_infinite_lives)
	_adminPanel.title_requested.connect(_admin_return_to_title)
	_adminPanel.deactivate_requested.connect(_admin_deactivate)

func _build_store_capture_rehearsal_badge() -> void:
	var layer := CanvasLayer.new()
	layer.layer = 90
	add_child(layer)
	var bar := ColorRect.new()
	bar.color = Color(0.02, 0.025, 0.055, 0.94)
	bar.mouse_filter = Control.MOUSE_FILTER_IGNORE
	bar.set_anchors_preset(Control.PRESET_TOP_WIDE)
	bar.offset_bottom = 28.0
	layer.add_child(bar)
	var label := Label.new()
	label.text = "APERÇU LOCAL · REMPLACER PAR UNE CAPTURE iOS"
	label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	label.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	label.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	label.add_theme_color_override("font_color", Color(0.62, 0.95, 1.0))
	label.add_theme_font_size_override("font_size", 11)
	bar.add_child(label)

func _prepare_store_gameplay(stage: int, boost: bool) -> void:
	demo = false
	_attract = false
	_set_campaign_mode("generated")
	var max_index := maxi(0, _pack_level_count(_generatedPack) - 1)
	var level_index := clampi(stage - 1, 0, max_index)
	game.start_game(1, game.editor_level_base(level_index) + 180.0)
	# 1,2 s de jeu déterministe : assez pour lancer et animer la bille, mais le
	# premier mur reste à moyenne distance pour une composition lisible.
	for _tick in range(72):
		DemoBot.demo_input(game, inp)
		game.step(C.FIXED_DT, inp)
		if String(game.status) in ["gameover", "win"]:
			break
	game.status = "playing"
	game.events.clear()
	_storeCaptureFrozen = true
	_forceBoostShot = boost
	game.boostFx = boost
	_touchBoostT = 0.9 if boost else 0.0

func _prepare_store_map() -> void:
	demo = false
	_attract = false
	game.status = "title"
	profile["bestStage"] = 18
	profile["bestCompletedStage"] = 18
	var capture_records: Dictionary = {}
	for stage in range(1, 19):
		var time_rank := 3 if stage % 3 != 0 else 2
		var precision_rank := 3 if stage % 4 == 0 else (2 if stage % 2 == 0 else 1)
		var rebound_rank := 3 if stage % 5 == 0 else 2
		capture_records[PerformanceMedals.record_key("generated", stage)] = PerformanceMedals.pack(time_rank, precision_rank, rebound_rank)
	profile["stageMedals"] = capture_records
	_set_campaign_mode("generated")
	_chapterSelected = 5
	_chapterMapOpen = true

func _prepare_store_editor() -> void:
	if _editor == null:
		return
	if not _editor.active:
		_editor.toggle()
	_editor.pack = EditorLevel.normalize_pack({"title": "Episode 1 · brouillon", "levels": [{
		"obstacles": [
			{"id": "o1", "z": 900.0, "x": 0.0, "y": 0.0, "w": 300.0, "h": 240.0, "d": 200.0, "cube": true, "color": "ff5f46"},
			{"id": "o2", "z": 1320.0, "x": -210.0, "y": 180.0, "w": 230.0, "h": 230.0, "d": 220.0, "shape": "sphere", "color": "3fd0ff"},
		],
		"gates": [{"id": "g1", "z": 1900.0, "holes": [{"x": 0.0, "y": 0.0, "w": 460.0, "h": 380.0}]}],
		"magnets": [{"id": "m1", "z": 620.0, "side": 1, "zr": 400.0, "strength": 900.0}],
	}]})
	_editor._apply_pack()
	_editor._tool = "select"
	_editor.set_selection(0, "obstacle", "o1")
	game.playerZ = 80.0
	_editor._refresh_all()

func _configure_store_capture_scene() -> void:
	if not _storeCaptureMode:
		return
	_titleSinceMs = Time.get_ticks_msec()
	_optionsOpen = false
	_dataOptionsOpen = false
	_chapterMapOpen = false
	_paywallOpen = false
	match _storeCaptureScene:
		"title":
			demo = false
			_attract = false
			_set_campaign_mode("generated")
			_titleSelection = "episode1"
			game.status = "title"
		"tunnel":
			_prepare_store_gameplay(2, false)
		"boost":
			_prepare_store_gameplay(5, true)
		"daily":
			demo = false
			_attract = false
			_set_campaign_mode("daily")
			game.status = "title"
		"map":
			_prepare_store_map()
		"editor":
			_prepare_store_editor()
		"accessibility":
			demo = false
			_attract = false
			_set_campaign_mode("generated")
			game.status = "title"
			_optionsOpen = true
			_set_touch_controls(MobileControls.MODE_CLASSIC, false)
			_set_reduced_fx(true, false)
			_set_color_mode(Accessibility.COLOR_ASSIST, false)
			_set_hud_size(Accessibility.HUD_LARGE, false)
	if _storeCaptureRehearsal:
		_build_store_capture_rehearsal_badge()
	_request_hud_refresh()
	print("STORE_CAPTURE_READY scene=%s rehearsal=%s" % [_storeCaptureScene, _storeCaptureRehearsal])

func _admin_submit_code(code: String) -> void:
	if _adminPanel == null:
		return
	if _adminAccess == null or not _adminAccess.validate_code(code):
		_adminPanel.reject_code()
		return
	if not _adminActive:
		_adminSavedRunCheckpoint = _runCheckpoint.duplicate(true)
		_adminSavedCampaignMode = _campaignMode
		_adminSavedTitleSelection = _titleSelection
		_adminSavedProfile = profile.duplicate(true)
		if commerce != null:
			_adminSavedFull = commerce.full_game_unlocked
			_adminSavedEditor = commerce.level_editor_unlocked
			_adminSavedNoAds = commerce.remove_ads
	profile = _adminAccess.session_profile(profile, _pack_level_count(_generatedPack))
	_adminActive = true
	# Isole immédiatement la session de test du journal de progression existant.
	_activeRunId = ""
	_runCheckpoint = {}
	_firstMinuteActive = false
	if commerce != null:
		# Déverrouillage strictement en mémoire : aucun appel à save_state().
		commerce.full_game_unlocked = true
		commerce.level_editor_unlocked = true
		commerce.remove_ads = true
		_lastCommerceFull = true
		_lastCommerceEditor = true
	_admin_set_infinite_lives(_adminPanel.infinite_lives_enabled())
	_adminPanel.unlock()
	_progressionNotice = "ADMIN LOCAL · PROGRESSION NON SAUVEE"
	_request_hud_refresh()


func _admin_god_mode_enabled() -> bool:
	return _adminActive and _adminPanel != null and _adminPanel.god_mode_enabled()

func _admin_test_stage(stage: int) -> void:
	if not _adminActive or game == null:
		return
	var stage_count := _pack_level_count(_generatedPack)
	if stage_count <= 0:
		return
	var selected := clampi(stage, 1, stage_count)
	demo = false
	_attract = false
	_tutorialOpen = false
	_tutorialMode = false
	_tutorialComplete = false
	_tutorialFailed = false
	_optionsOpen = false
	_dataOptionsOpen = false
	_chapterMapOpen = false
	_paywallOpen = false
	_demoCompletion.clear()
	_pendingTap = false
	_touchBoostT = 0.0
	_set_campaign_mode("generated")
	game.start_game(1, game.editor_level_base(selected - 1))
	game.infiniteLives = _adminPanel.infinite_lives_enabled()
	_activeRunId = ""
	_runCheckpoint = {}
	_firstMinuteActive = false
	_progressionNotice = "ADMIN LOCAL · STAGE %d · NON SAUVE" % selected
	_adminPanel.close()
	_request_hud_refresh()

func _admin_open_editor() -> void:
	if not _adminActive or _editor == null:
		return
	var selected: int = int(_adminPanel.selected_stage()) if _adminPanel != null else 1
	if not _seed_episode_draft_if_needed():
		_progressionNotice = "ADMIN · CREATION DU BROUILLON IMPOSSIBLE"
		_request_hud_refresh()
		return
	_adminPanel.close()
	_set_campaign_mode("official")
	_editor.select_level(selected - 1)
	if not _editor.active:
		_editor.toggle()
	_progressionNotice = "ADMIN LOCAL · BROUILLON EPISODE 1"
	_request_hud_refresh()

func _seed_episode_draft_if_needed() -> bool:
	if FileAccess.file_exists(OFFICIAL_SAVE_PATH):
		return true
	if _generatedPack.is_empty():
		return false
	var draft := EditorLevel.normalize_pack(_generatedPack.duplicate(true))
	draft["title"] = "Ricochey Episode 1 Draft"
	var file := FileAccess.open(OFFICIAL_SAVE_PATH, FileAccess.WRITE)
	if file == null:
		return false
	file.store_string(JSON.stringify(draft, "\t"))
	file.close()
	_officialPack = draft
	return true

func _admin_set_infinite_lives(enabled: bool) -> void:
	if _adminActive and game != null:
		game.infiniteLives = enabled
	_request_hud_refresh()


func _admin_return_to_title() -> void:
	if not _adminActive or game == null:
		return
	if _editor != null and _editor.active:
		_editor.toggle()
	demo = false
	_attract = false
	_optionsOpen = false
	_dataOptionsOpen = false
	_cosmeticsOpen = false
	_chapterMapOpen = false
	_paywallOpen = false
	_set_campaign_mode("generated")
	game.infiniteLives = _admin_god_mode_enabled()
	game.status = "title"
	_progressionNotice = "ADMIN LOCAL · TOUT DEBLOQUE · NON SAUVE"
	_adminPanel.close()
	_request_hud_refresh()


func _admin_deactivate() -> void:
	if not _adminActive:
		if _adminPanel != null:
			_adminPanel.lock_and_close()
		return
	if _editor != null and _editor.active:
		_editor.toggle()
	_adminActive = false
	if game != null:
		game.infiniteLives = false
		game.status = "title"
	if commerce != null:
		commerce.full_game_unlocked = _adminSavedFull
		commerce.level_editor_unlocked = _adminSavedEditor
		commerce.remove_ads = _adminSavedNoAds
		_lastCommerceFull = commerce.has_full_game()
		_lastCommerceEditor = commerce.has_level_editor()
	if not _adminSavedProfile.is_empty():
		profile = _adminSavedProfile.duplicate(true)
	_adminSavedProfile = {}
	_hapticsEnabled = bool(profile.get("haptics", true))
	if audio != null:
		audio.set_muted(bool(profile.get("muted", false)))
	if game != null:
		game.difficulty = int(profile.get("difficulty", 1))
	_activeRunId = ""
	_firstMinuteActive = false
	_progressionNotice = ""
	_runCheckpoint = _adminSavedRunCheckpoint.duplicate(true)
	var restore_mode := _adminSavedCampaignMode
	_set_campaign_mode(restore_mode)
	if _adminSavedTitleSelection in ["episode1", "episode2", "episode3", "infinite", "daily"]:
		_titleSelection = _adminSavedTitleSelection
	_adminSavedRunCheckpoint = {}
	if _adminPanel != null:
		_adminPanel.lock_and_close()
	_request_hud_refresh()

func _editor_pack() -> Dictionary:
	if _editor != null:
		return _editor.get_pack()
	return _personalPack

func _pack_level_count(pack) -> int:
	if typeof(pack) == TYPE_DICTIONARY and typeof(pack.get("levels")) == TYPE_ARRAY:
		return int(pack["levels"].size())
	return 0

func _authored_level_count(pack) -> int:
	if typeof(pack) != TYPE_DICTIONARY or typeof(pack.get("levels")) != TYPE_ARRAY:
		return 0
	var n := 0
	for level in (pack["levels"] as Array):
		if typeof(level) != TYPE_DICTIONARY:
			continue
		var l: Dictionary = level
		if _level_array_size(l, "gates") > 0 \
			or _level_array_size(l, "obstacles") > 0 \
			or _level_array_size(l, "powerups") > 0 \
			or _level_array_size(l, "magnets") > 0 \
			or _level_array_size(l, "finishes") > 0:
			n += 1
	return n

func _level_array_size(level: Dictionary, key: String) -> int:
	var v = level.get(key, [])
	return int(v.size()) if typeof(v) == TYPE_ARRAY else 0

func _empty_campaign_opens_editor(mode: String) -> bool:
	return (mode == "official" and _authored_level_count(_officialPack) <= 0) \
		or (mode == "personal" and _authored_level_count(_personalPack) <= 0)

func _open_editor_slot(mode: String) -> void:
	_set_campaign_mode(mode)
	_sync_editor_slot(mode)
	if _editor != null and not _editor.active:
		_editor.toggle()
	_request_hud_refresh()

func _request_hud_refresh() -> void:
	if _hud == null:
		return
	_hud.demo = demo
	_hud.editor_active = _editor != null and _editor.active
	_hud.admin_available = _adminPanel != null
	_hud.admin_active = _adminActive
	_hud.campaign_mode = _campaignMode
	_hud.title_selection = _titleSelection
	_hud.official_count = _authored_level_count(_officialPack)
	_hud.generated_count = _pack_level_count(_generatedPack)
	_hud.personal_count = _authored_level_count(_personalPack)
	_hud.episode_two_available = EpisodeCatalog.is_available("episode2")
	_hud.episode_three_available = EpisodeCatalog.is_available("episode3")
	_hud.options_open = _optionsOpen
	_hud.data_options_open = _dataOptionsOpen
	_hud.local_telemetry_enabled = _localTelemetry.is_enabled()
	_hud.local_telemetry_count = _localTelemetry.event_count()
	_hud.local_telemetry_status = _localTelemetryStatus
	_hud.difficulty = game.difficulty if game != null else _hud.difficulty
	_hud.render_quality = _renderQuality
	_hud.touch_controls = _touchControls
	_hud.reduced_fx = _reducedFx
	_hud.color_mode = _colorMode
	_hud.hud_size = _hudSize
	_hud.sound_enabled = not bool(profile.get("muted", false))
	_hud.haptics_enabled = _hapticsEnabled
	_hud.touch_mode = _touchMode
	_hud.touch_boost_active = _touchBoostT > 0.0
	_hud.game_layout_mode = _layoutMode
	_hud.layout_toggle_visible = _layout_switch_visible()
	_hud.paywall_open = _paywallOpen
	_hud.paywall_kind = _paywallKind
	_hud.paywall_message = _paywallMessage
	_hud.demo_completion_celebrating = _demoCompletion.is_celebrating()
	_hud.tutorial_open = _tutorialOpen
	_hud.tutorial_mode = _tutorialMode
	_hud.tutorial_step = _tutorialStep
	_hud.tutorial_complete = _tutorialComplete
	_hud.tutorial_failed = _tutorialFailed
	_hud.tutorial_elapsed_ms = _tutorialElapsedMs
	_hud.onboarding_summary = _onboardingSummary
	_sync_progression_hud()
	if commerce != null:
		_hud.full_game_unlocked = commerce.has_full_game()
		_hud.editor_unlocked = commerce.has_level_editor()
		_hud.free_stage_count = RicocheyCommerce.FREE_STAGE_COUNT
		_hud.store_message = commerce.last_message
		_hud.paywall_buy_label = commerce.purchase_label(_paywall_product())
		_hud.paywall_restore_label = commerce.restore_label()
		_hud.paywall_buy_enabled = commerce.is_store_available() and not commerce.is_busy()
	_hud.queue_redraw()

func _runtime_setup_args(args: Array) -> Array:
	var out := args.duplicate()
	if _web_local_store_flag("store-sandbox") and not out.has(RicocheyCommerce.WEB_LOCAL_SANDBOX_ARG):
		out.append(RicocheyCommerce.WEB_LOCAL_SANDBOX_ARG)
	if (out.has("--store-sandbox") or out.has(RicocheyCommerce.WEB_LOCAL_SANDBOX_ARG)) and not out.has("--no-attract"):
		out.append("--no-attract")
	if _web_local_store_flag("store-reset") and not out.has("--store-reset"):
		out.append("--store-reset")
	return out

## Le simulateur achat Web est impossible sur le domaine public : il exige à la
## fois localhost et le paramètre explicite ?store-sandbox=1.
func _web_local_store_flag(parameter: String) -> bool:
	if not OS.has_feature("web"):
		return false
	var safe_parameter := parameter.replace("'", "")
	var script := "(() => { try { const h = location.hostname; return (h === 'localhost' || h === '127.0.0.1' || h === '::1') && new URLSearchParams(location.search).get('%s') === '1'; } catch (_) { return false; } })()" % safe_parameter
	var enabled: Variant = JavaScriptBridge.eval(script, true)
	return bool(enabled)

func _web_local_admin_requested() -> bool:
	return _web_local_store_flag("admin")

func _on_commerce_changed() -> void:
	if commerce == null:
		return
	var full := commerce.has_full_game()
	var editor := commerce.has_level_editor()
	var access_changed := full != _lastCommerceFull or editor != _lastCommerceEditor
	_lastCommerceFull = full
	_lastCommerceEditor = editor
	if _paywallOpen:
		_paywallMessage = commerce.last_message
		if commerce.owns_entitlement(_paywallKind):
			if _demoCompletion.is_offer():
				_finish_demo_completion_to_title()
			else:
				_paywallOpen = false
				_set_campaign_mode(_campaignMode)
			return
	if access_changed and game != null and String(game.status) in ["title", "intro"]:
		_set_campaign_mode(_campaignMode)
		return
	_request_hud_refresh()

func _refresh_daily_if_needed(force := false) -> bool:
	if _storeCaptureMode:
		return false
	var now := Time.get_ticks_msec()
	if not force and now - _dailyClockProbeMs < 60000:
		return false
	_dailyClockProbeMs = now
	var current := DailyChallenge.current_id()
	if current == _dailyId:
		return false
	_dailyId = current
	_dailyPack = DailyChallenge.build_pack(_generatedPack, _dailyId)
	_dailyState = DailyChallenge.load_state()
	if String(_runCheckpoint.get("status", "")) == "active" \
		and String(_runCheckpoint.get("mode", "")) == "daily" \
		and (String(_runCheckpoint.get("challenge_id", "")) != _dailyId \
			or int(_runCheckpoint.get("challenge_ruleset", 0)) != DailyChallenge.RULESET_VERSION):
		RunCheckpoint.clear()
		_runCheckpoint = {}
		_activeRunId = ""
	if game != null and _campaignMode == "daily" and String(game.status) in ["title", "intro"]:
		_set_campaign_mode("daily")
	else:
		_request_hud_refresh()
	return true

func _sync_progression_hud() -> void:
	if _hud == null:
		return
	var resume := _title_can_resume_checkpoint()
	_hud.resume_available = resume
	_hud.resume_stage = int(_runCheckpoint.get("stage", 1)) if resume else 1
	_hud.resume_mode = String(_runCheckpoint.get("mode", "")) if resume else ""
	var level_info := Progression.level_info(float(profile.get("xp", 0)))
	_hud.profile_level = int(level_info.get("level", 1))
	_hud.profile_best_stage = int(profile.get("bestStage", 0))
	_hud.profile_shards = int(profile.get("shards", 0))
	_hud.cosmetics_open = _cosmeticsOpen
	_hud.cosmetics_status = _cosmeticsStatus
	_hud.cosmetic_ball_skin = Cosmetics.equipped_index(profile, Cosmetics.KIND_BALL)
	_hud.cosmetic_paddle_skin = Cosmetics.equipped_index(profile, Cosmetics.KIND_PADDLE)
	_hud.cosmetic_owned_ball = (profile.get("ownedBall", [0]) as Array).duplicate() if profile.get("ownedBall", [0]) is Array else [0]
	_hud.cosmetic_owned_paddle = (profile.get("ownedPaddle", [0]) as Array).duplicate() if profile.get("ownedPaddle", [0]) is Array else [0]
	_hud.profile_medals = Progression.total_medal_points(profile)
	var daily_view := DailyChallenge.view_for(_dailyState, _dailyId)
	_hud.daily_id = _dailyId
	_hud.daily_best_score = int(daily_view.get("best_score", 0))
	_hud.daily_best_stage = int(daily_view.get("best_stage", 0))
	_hud.daily_attempts = int(daily_view.get("attempts", 0))
	_hud.daily_streak = int(daily_view.get("streak", 0))
	_hud.daily_cleared = bool(daily_view.get("cleared", false))
	_hud.daily_online_status = game_center.status_label() if game_center != null else ""
	var title_mode := _title_runtime_mode()
	var map_model := {"count": 0, "current": 0, "total_stages": 0, "chapters": []} \
		if title_mode in ["", "daily", "infinite"] else CampaignMap.build(profile, title_mode, _campaign_stage_count(title_mode))
	var chapter_count := int(map_model.get("count", 0))
	if chapter_count > 0:
		_chapterSelected = clampi(_chapterSelected, 1, chapter_count)
	else:
		_chapterSelected = 1
	_hud.profile_chapter = int(map_model.get("current", 0))
	_hud.profile_chapter_count = chapter_count
	_hud.profile_best_score = int(daily_view.get("best_score", 0)) if title_mode == "daily" else (Progression.best_score(profile, title_mode) if title_mode != "" else 0)
	_hud.chapter_map_open = _chapterMapOpen
	_hud.chapter_map_mode = title_mode if title_mode != "" else "generated"
	_hud.chapter_map_total_stages = int(map_model.get("total_stages", 0))
	_hud.chapter_map_selected = _chapterSelected
	_hud.chapter_map_chapters = map_model.get("chapters", [])
	_hud.progression_notice = _progressionNotice
	_hud.medal_toast_title = _medalToastTitle
	_hud.medal_toast_detail = _medalToastDetail
	_hud.medal_toast_t = _medalToastT

func _new_run_id() -> String:
	return "%d-%d-%d" % [int(Time.get_unix_time_from_system()), Time.get_ticks_usec(), randi()]

func _checkpoint_stage_limit(mode: String) -> int:
	if mode == "infinite":
		return RunCheckpoint.MAX_STAGE
	var pack := _pack_for_mode(mode)
	var count := _pack_level_count(pack)
	if mode in ["official", "personal"] and _authored_level_count(pack) <= 0:
		return 0
	if commerce != null and commerce.uses_demo_pack(mode):
		count = mini(count, RicocheyCommerce.FREE_STAGE_COUNT)
	return count

func _checkpoint_can_resume(checkpoint: Dictionary) -> bool:
	if checkpoint.is_empty() or String(checkpoint.get("status", "")) != "active":
		return false
	var mode := String(checkpoint.get("mode", ""))
	var stage := int(checkpoint.get("stage", 0))
	var challenge_matches := mode != "daily" or (String(checkpoint.get("challenge_id", "")) == _dailyId \
		and int(checkpoint.get("challenge_ruleset", 0)) == DailyChallenge.RULESET_VERSION)
	return mode in RunCheckpoint.MODES and _mode_is_startable(mode) \
		and challenge_matches and stage >= 1 and stage <= _checkpoint_stage_limit(mode)

func _title_can_resume_checkpoint() -> bool:
	if not _checkpoint_can_resume(_runCheckpoint):
		return false
	return String(_runCheckpoint.get("mode", "")) == _title_runtime_mode()

func _checkpoint_start_z(stage: int) -> float:
	var index := maxi(0, stage - 1)
	return game.editor_level_base(index) if game.editorPack != null else float(index) * C.STAGE_SPAN

## Au boot, termine d'abord une récompense éventuellement interrompue, puis sélectionne
## automatiquement le mode de la reprise active sans lancer la partie à la place du joueur.
func _prepare_run_checkpoint() -> void:
	if String(_runCheckpoint.get("status", "")) == "terminal":
		_credit_terminal_checkpoint(_runCheckpoint)
	if _checkpoint_can_resume(_runCheckpoint):
		_set_campaign_mode(String(_runCheckpoint.get("mode", "generated")))
	elif not _runCheckpoint.is_empty() and String(_runCheckpoint.get("status", "")) == "active":
		RunCheckpoint.clear()
		_runCheckpoint = {}

func _active_checkpoint_state() -> Dictionary:
	return {
		"stage": game.stage(),
		"score": maxi(0, game.score),
		"lives": maxi(1, game.lives),
		"walls_broken": maxi(0, game.wallsBroken),
		"continues": clampi(game.continues, 0, RunCheckpoint.MAX_CONTINUES),
		"difficulty": clampi(game.difficulty, 0, 2),
		"stage_time": maxf(1.0, game.stageTime),
		"baseline_score": _runBaselineScore,
		"baseline_walls": _runBaselineWalls,
		"baseline_stage": _runBaselineStage,
		"challenge_id": _dailyId if _campaignMode == "daily" else "",
		"challenge_ruleset": DailyChallenge.RULESET_VERSION if _campaignMode == "daily" else 0,
	}

func _save_active_checkpoint() -> bool:
	if _activeRunId == "" or demo or _tutorialMode:
		return false
	var checkpoint := RunCheckpoint.make_active(_activeRunId, _campaignMode, _active_checkpoint_state())
	if checkpoint.is_empty() or not RunCheckpoint.save(checkpoint):
		_progressionNotice = "REPRISE NON SAUVEE"
		return false
	_runCheckpoint = checkpoint
	_lastCheckpointStage = int(checkpoint.get("stage", game.stage()))
	return true

func _begin_active_run(mode: String, baseline_score: int, baseline_walls: int, baseline_stage: int) -> void:
	if String(_runCheckpoint.get("status", "")) == "terminal" and not _credit_terminal_checkpoint(_runCheckpoint):
		# Ne jamais écraser une récompense en attente. La nouvelle partie peut continuer,
		# mais elle ne remplace le journal qu'une fois le profil à nouveau inscriptible.
		_activeRunId = ""
		return
	_activeRunId = _new_run_id()
	_runBaselineScore = maxi(0, baseline_score)
	_runBaselineWalls = maxi(0, baseline_walls)
	_runBaselineStage = maxi(1, baseline_stage)
	_lastCheckpointStage = game.stage()
	_progressionNotice = ""
	_begin_stage_metrics(game.stage())
	_save_active_checkpoint()

## Une vie perdue est persistée, mais le score du demi-stage reste celui de la frontière :
## recharger ne rend donc ni la vie ni les points gagnés avant le crash.
func _refresh_active_checkpoint_lives() -> void:
	if not _checkpoint_can_resume(_runCheckpoint) or _activeRunId == "":
		return
	var checkpoint := _runCheckpoint.duplicate(true)
	checkpoint["lives"] = maxi(1, game.lives)
	checkpoint["continues"] = clampi(game.continues, 0, RunCheckpoint.MAX_CONTINUES)
	checkpoint["difficulty"] = clampi(game.difficulty, 0, 2)
	checkpoint = RunCheckpoint.normalize(checkpoint)
	if RunCheckpoint.save(checkpoint):
		_runCheckpoint = checkpoint

func _checkpoint_stage_if_needed() -> void:
	if _activeRunId == "" or demo or _tutorialMode:
		return
	var stage_now := game.stage()
	if stage_now > _lastCheckpointStage:
		_save_active_checkpoint()

func _begin_stage_metrics(stage: int) -> void:
	_stageMetricStage = maxi(1, stage)
	_stageMetricStartTime = game.time
	_stageMetricHits = 0
	_stageMetricPerfects = 0
	_stageMetricDeaths = 0
	_stageMetricBoosts = 0
	_stageMetricFinalized = false
	_stageRecoveryGain = 0
	_stageRecoveryChapter = false

func _track_stage_metric_event(event: Dictionary) -> void:
	if _activeRunId == "" or demo or _tutorialMode:
		return
	match String(event.get("type", "")):
		"paddle":
			_stageMetricHits += 1
		"perfect":
			_stageMetricPerfects += 1
		"lose":
			_stageMetricDeaths += 1
		"stage_recovery":
			_stageRecoveryGain = maxi(_stageRecoveryGain, int(event.get("points", 0)))
		"chapter_recovery":
			_stageRecoveryGain = maxi(_stageRecoveryGain, int(event.get("points", 0)))
			_stageRecoveryChapter = true

func _rank_short(rank: int) -> String:
	return ["—", "BRONZE", "ARGENT", "OR"][clampi(rank, PerformanceMedals.NONE, PerformanceMedals.GOLD)]

func _track_local_boost_input() -> void:
	var boost_now := inp != null and inp.advanceFast
	if boost_now and not _previousBoostInput \
		and _activeRunId != "" and not _stageMetricFinalized \
		and not demo and not _tutorialMode and not (_editor != null and _editor.test_mode):
		_stageMetricBoosts += 1
	_previousBoostInput = boost_now

func _record_local_stage_result(outcome: String) -> void:
	if _stageMetricFinalized or _activeRunId == "" or not outcome in LocalTelemetry.ALLOWED_OUTCOMES:
		return
	if demo or _tutorialMode or (_editor != null and _editor.test_mode) or not _localTelemetry.is_enabled():
		return
	var elapsed_ms := maxi(0, int(round((game.time - _stageMetricStartTime) * 1000.0)))
	if _localTelemetry.record_stage_result({
		"mode": EpisodeCatalog.data_mode(_campaignMode),
		"stage": _stageMetricStage,
		"difficulty": game.difficulty,
		"outcome": outcome,
		"duration_ms": elapsed_ms,
		"hits": _stageMetricHits,
		"perfects": _stageMetricPerfects,
		"deaths": _stageMetricDeaths,
		"boosts": _stageMetricBoosts,
	}):
		_stageMetricFinalized = true
		_localTelemetry.save()

## Appelée après ingestion des events de la frame : les derniers ricochets du stage
## appartiennent donc bien au stage terminé, jamais au suivant.
func _finalize_stage_metrics_if_needed() -> void:
	if _activeRunId == "" or demo or _tutorialMode:
		return
	var stage_now := game.stage()
	if stage_now <= _stageMetricStage:
		return
	var elapsed_ms := maxi(0, int(round((game.time - _stageMetricStartTime) * 1000.0)))
	var budget_ms := int(round(C.stage_time_budget(_stageMetricStage) * 1000.0))
	var medals := PerformanceMedals.evaluate(
		_stageMetricStage,
		elapsed_ms,
		budget_ms,
		_stageMetricHits,
		_stageMetricPerfects,
		_stageMetricHits,
		_stageMetricDeaths
	)
	var gain := {"delta": 0}
	if _campaignMode != "daily":
		gain = Progression.apply_stage_medals(profile, _campaignMode, _stageMetricStage, int(medals["code"]))
		Progression.note_best_score(profile, _campaignMode, game.score)
		if not Storage.save_profile(profile):
			_progressionNotice = "MEDAILLES EN ATTENTE"
	_medalToastTitle = "MEDAILLES STAGE %d%s" % [_stageMetricStage, "  +%d" % int(gain["delta"]) if int(gain["delta"]) > 0 else ""]
	if _stageRecoveryChapter:
		_medalToastTitle = "CHAPITRE %d  ·  VIES RESTAUREES" % int(ceili(float(stage_now) / 4.0))
	elif _stageRecoveryGain > 0:
		_medalToastTitle += "  ·  +%d VIE%s" % [_stageRecoveryGain, "S" if _stageRecoveryGain > 1 else ""]
	_medalToastDetail = "TEMPS %s  ·  PRECISION %s  ·  RICOCHETS %s" % [
		_rank_short(int(medals["time"])),
		_rank_short(int(medals["precision"])),
		_rank_short(int(medals["rebounds"])),
	]
	_medalToastT = 4.5
	_record_local_stage_result("cleared")
	_begin_stage_metrics(stage_now)

func _format_progression_notice(result: Dictionary) -> String:
	var text := "+%d ECLATS  +%d XP" % [int(result.get("shards", 0)), int(result.get("xp", 0))]
	if bool(result.get("newRecord", false)):
		text += "  NOUVEAU RECORD"
	var achievements: Array = result.get("newAchievements", [])
	if not achievements.is_empty():
		text += "  SUCCES"
	return text

## Crédite une terminaison une seule fois. lastRunId et le fichier terminal forment un
## mini journal transactionnel : fermeture à n'importe quel point = reprise au prochain boot.
func _credit_terminal_checkpoint(checkpoint: Dictionary) -> bool:
	var run_id := String(checkpoint.get("run_id", ""))
	if run_id == "":
		return false
	if String(profile.get("lastRunId", "")) == run_id:
		RunCheckpoint.clear()
		_runCheckpoint = {}
		_activeRunId = ""
		return true
	var mode := String(checkpoint.get("mode", "generated"))
	var daily_result: Dictionary = {}
	if mode == "daily":
		daily_result = DailyChallenge.record_result(
			run_id,
			String(checkpoint.get("challenge_id", "")),
			int(checkpoint.get("final_score", 0)),
			int(checkpoint.get("final_stage", 1)),
			bool(checkpoint.get("challenge_complete", false)),
			DailyChallenge.PATH,
			int(checkpoint.get("challenge_ruleset", 0))
		)
		if not bool(daily_result.get("ok", false)):
			_progressionNotice = "SAUVEGARDE DEFI EN ATTENTE"
			return false
		_dailyState = DailyChallenge.load_state()
		# Le classement est une réplication best-effort : sa panne ne bloque jamais
		# la sauvegarde du défi ni les récompenses locales.
		if bool(daily_result.get("improved", false)) and game_center != null:
			game_center.enqueue_daily(
				run_id,
				String(checkpoint.get("challenge_id", "")),
				int(checkpoint.get("challenge_ruleset", 0)),
				int(checkpoint.get("final_score", 0))
			)
	var candidate := profile.duplicate(true)
	var result := Progression.apply_run(candidate, {
		"score": int(checkpoint.get("reward_score", 0)),
		"stageReached": int(checkpoint.get("final_stage", 1)),
		"rewardStage": int(checkpoint.get("reward_stage", 1)),
		"wallsBroken": int(checkpoint.get("reward_walls", 0)),
	})
	candidate["lastRunId"] = run_id
	if mode != "daily":
		candidate["difficulty"] = int(checkpoint.get("difficulty", candidate.get("difficulty", 1)))
		Progression.note_best_score(candidate, mode, int(checkpoint.get("final_score", 0)))
	if not Storage.save_profile(candidate):
		_progressionNotice = "SAUVEGARDE PROFIL EN ATTENTE"
		return false
	profile = candidate
	_progressionNotice = _format_progression_notice(result)
	if mode == "daily":
		_progressionNotice += "  DEFI BEST %d  SERIE %d" % [int(daily_result.get("best_score", 0)), int(daily_result.get("streak", 0))]
	RunCheckpoint.clear()
	_runCheckpoint = {}
	_activeRunId = ""
	return true

func _finish_active_run() -> void:
	if _activeRunId == "" or demo or _tutorialMode:
		return
	var active := _runCheckpoint
	if active.is_empty() or String(active.get("run_id", "")) != _activeRunId:
		active = RunCheckpoint.make_active(_activeRunId, _campaignMode, _active_checkpoint_state())
	var final_stage := maxi(1, game.stage())
	var terminal := RunCheckpoint.make_terminal(active, {
		"final_score": maxi(0, game.score),
		"final_walls": maxi(0, game.wallsBroken),
		"final_stage": final_stage,
		"reward_score": maxi(0, game.score - _runBaselineScore),
		"reward_walls": maxi(0, game.wallsBroken - _runBaselineWalls),
		"reward_stage": maxi(1, final_stage - _runBaselineStage + 1),
		"challenge_complete": _campaignMode == "daily" and String(game.status) == "win",
	})
	if terminal.is_empty() or not RunCheckpoint.save(terminal):
		_progressionNotice = "SAUVEGARDE PROFIL EN ATTENTE"
		return
	_runCheckpoint = terminal
	_credit_terminal_checkpoint(terminal)

func _resume_checkpoint_run() -> bool:
	if not _checkpoint_can_resume(_runCheckpoint):
		return false
	var checkpoint := _runCheckpoint.duplicate(true)
	var mode := String(checkpoint.get("mode", "generated"))
	_tutorialOpen = false
	_tutorialMode = false
	_tutorialComplete = false
	_tutorialFailed = false
	demo = false
	_attract = false
	_pendingTap = false
	_touchBoostT = 0.0
	_paywallOpen = false
	_demoCompletion.clear()
	game.infiniteLives = _admin_god_mode_enabled()
	_set_campaign_mode(mode)
	game.start_game(1, _checkpoint_start_z(int(checkpoint.get("stage", 1))))
	game.score = int(checkpoint.get("score", 0))
	game._scoreF = 0.0
	game.wallsBroken = int(checkpoint.get("walls_broken", 0))
	game.lives = int(checkpoint.get("lives", C.START_LIVES))
	game.continues = int(checkpoint.get("continues", RunCheckpoint.MAX_CONTINUES))
	game.difficulty = int(checkpoint.get("difficulty", profile.get("difficulty", 1)))
	game.stageTime = float(checkpoint.get("stage_time", game.stageTime))
	_activeRunId = String(checkpoint.get("run_id", ""))
	_runBaselineScore = int(checkpoint.get("baseline_score", 0))
	_runBaselineWalls = int(checkpoint.get("baseline_walls", 0))
	_runBaselineStage = int(checkpoint.get("baseline_stage", game.stage()))
	_lastCheckpointStage = int(checkpoint.get("stage", game.stage()))
	_progressionNotice = ""
	_begin_stage_metrics(game.stage())
	_begin_first_minute_tracking()
	return true

func _ensure_pack_min_levels(pack: Dictionary, title: String, min_levels := 1) -> Dictionary:
	var out := EditorLevel.normalize_pack(pack)
	while out["levels"].size() < maxi(1, int(min_levels)):
		out["levels"].append(EditorLevel.default_level(out["levels"].size()))
	out["title"] = title
	return EditorLevel.normalize_pack(out)

func _load_slot_pack(path: String, title: String, min_levels := 1) -> Dictionary:
	if not FileAccess.file_exists(path):
		var fresh := EditorLevel.default_pack(min_levels)
		fresh["title"] = title
		return fresh
	var f := FileAccess.open(path, FileAccess.READ)
	if f == null:
		var fallback := EditorLevel.default_pack(min_levels)
		fallback["title"] = title
		return fallback
	var parsed = JSON.parse_string(f.get_as_text())
	if typeof(parsed) == TYPE_DICTIONARY:
		return _ensure_pack_min_levels(parsed, title, min_levels)
	var repaired := EditorLevel.default_pack(min_levels)
	repaired["title"] = title
	return repaired

func _slot_path(mode: String) -> String:
	return OFFICIAL_SAVE_PATH if mode == "official" else PERSONAL_SAVE_PATH

func _slot_title(mode: String) -> String:
	return "Ricochey Episode Draft" if mode == "official" else "Ricochey player levels"

func _sync_editor_slot(mode: String) -> Dictionary:
	if mode != "official" and mode != "personal":
		return {}
	_editorSlot = mode
	if _editor != null:
		var pack := _editor.set_slot(_slot_path(mode), _slot_title(mode), 50 if mode == "official" else 1)
		if mode == "official":
			_officialPack = _ensure_pack_min_levels(pack, _slot_title(mode), 50)
		else:
			_personalPack = EditorLevel.normalize_pack(pack)
		return pack
	if mode == "official":
		return _officialPack
	return _personalPack

func _pack_for_mode(mode: String) -> Dictionary:
	match mode:
		"official":
			return _officialPack
		"personal":
			return _personalPack
		"daily":
			return _dailyPack
	return _generatedPack

func _campaign_stage_count(mode: String) -> int:
	if mode == "infinite":
		return 0
	if _storeCaptureMode and _storeCaptureScene == "map" and mode == "generated":
		return _pack_level_count(_generatedPack)
	var pack := _pack_for_mode(mode)
	var count := _authored_level_count(pack) if mode in ["official", "personal"] else _pack_level_count(pack)
	if commerce != null and commerce.uses_demo_pack(mode):
		count = mini(count, RicocheyCommerce.FREE_STAGE_COUNT)
	return maxi(0, count)

func _title_runtime_mode() -> String:
	if _titleSelection == "daily":
		return "daily"
	return EpisodeCatalog.runtime_mode(_titleSelection)

func _select_title_mode(selection: String) -> void:
	var normalized := EpisodeCatalog.normalize_selection(selection)
	var runtime_mode := EpisodeCatalog.runtime_mode(normalized)
	if runtime_mode != "":
		_progressionNotice = ""
		_set_campaign_mode(runtime_mode)
		return
	# Les futurs épisodes existent dans le catalogue et le menu, mais aucun faux
	# contenu n'est lancé avant la génération, la retouche et la validation manuelles.
	_set_campaign_mode("generated")
	_titleSelection = normalized
	_paywallOpen = false
	_chapterMapOpen = false
	_progressionNotice = EpisodeCatalog.unavailable_message(normalized)
	_titleSinceMs = Time.get_ticks_msec()
	_request_hud_refresh()

func _start_title_selection() -> void:
	var runtime_mode := _title_runtime_mode()
	if runtime_mode == "":
		_progressionNotice = EpisodeCatalog.unavailable_message(_titleSelection)
		_request_hud_refresh()
		return
	_start_campaign_mode(runtime_mode)

func _set_campaign_mode(mode: String) -> void:
	var previous_mode := _campaignMode
	_campaignMode = mode if mode in ["official", "generated", "infinite", "personal", "daily"] else "generated"
	if _campaignMode == "daily":
		_titleSelection = "daily"
	elif _campaignMode in ["generated", "infinite"]:
		_titleSelection = EpisodeCatalog.selection_for_runtime_mode(_campaignMode)
	elif _campaignMode in ["official", "personal"]:
		_titleSelection = "episode1"
	if game != null:
		if _campaignMode == "daily":
			game.difficulty = DailyChallenge.DIFFICULTY
		elif previous_mode == "daily":
			game.difficulty = int(profile.get("difficulty", 1))
	_optionsOpen = false
	_tutorialOpen = false
	_chapterMapOpen = false
	_usingDemoPack = false
	if _campaignMode == "official" or _campaignMode == "personal":
		var pack := _sync_editor_slot(_campaignMode)
		if commerce != null and commerce.uses_demo_pack(_campaignMode):
			pack = commerce.demo_pack(pack, "Ricochey Episode Draft Demo")
			_usingDemoPack = true
		game.set_editor_pack(pack)
		game.endless = false
	elif _campaignMode == "infinite":
		game.clear_editor_pack()
		game.endless = true
	elif _campaignMode == "daily":
		game.set_editor_pack(_dailyPack)
		game.endless = false
	else:
		var gpack: Dictionary = _generatedPack
		if commerce != null and commerce.uses_demo_pack(_campaignMode):
			gpack = commerce.demo_pack(_generatedPack, "Ricochey Episode 1 Demo")
			_usingDemoPack = true
		game.set_editor_pack(gpack)
		game.endless = false
	game.campaignRecovery = _campaignMode != "infinite"
	game.editor_rebuild()
	if _campaignMode == "daily":
		_chapterSelected = 1
	else:
		var map_model := CampaignMap.build(profile, _campaignMode, _campaign_stage_count(_campaignMode))
		_chapterSelected = maxi(1, int(map_model.get("current", 1)))
	_titleSinceMs = Time.get_ticks_msec()
	_request_hud_refresh()

func _open_chapter_map() -> void:
	if _titleSelection == "daily":
		if game_center != null:
			game_center.show_daily_leaderboard()
		_request_hud_refresh()
		return
	var runtime_mode := _title_runtime_mode()
	if runtime_mode == "":
		_progressionNotice = EpisodeCatalog.unavailable_message(_titleSelection)
		_request_hud_refresh()
		return
	if runtime_mode == "infinite":
		_progressionNotice = "INFINI · PAS DE CARTE"
		_request_hud_refresh()
		return
	_optionsOpen = false
	_tutorialOpen = false
	_paywallOpen = false
	var map_model := CampaignMap.build(profile, runtime_mode, _campaign_stage_count(runtime_mode))
	_chapterSelected = maxi(1, int(map_model.get("current", 1)))
	_chapterMapOpen = true
	_titleSinceMs = Time.get_ticks_msec()
	_request_hud_refresh()

func _play_selected_chapter() -> bool:
	var runtime_mode := _title_runtime_mode()
	if runtime_mode == "" or runtime_mode in ["daily", "infinite"]:
		return false
	var map_model := CampaignMap.build(profile, runtime_mode, _campaign_stage_count(runtime_mode))
	var chapters: Array = map_model.get("chapters", [])
	for raw in chapters:
		if raw is Dictionary:
			var selected_data := raw as Dictionary
			if int(selected_data.get("chapter", 0)) == _chapterSelected and bool(selected_data.get("unlocked", false)):
				_start_campaign_mode_at(runtime_mode, int(selected_data.get("recommended_stage", 1)))
				return true
	return false

func _start_campaign_mode(mode: String) -> void:
	_start_campaign_mode_at(mode, 1)

func _start_campaign_mode_at(mode: String, requested_stage: int) -> void:
	if mode == "daily":
		_refresh_daily_if_needed(true)
		if _pack_level_count(_dailyPack) <= 0:
			_progressionNotice = "DEFI QUOTIDIEN INDISPONIBLE"
			_request_hud_refresh()
			return
	if _empty_campaign_opens_editor(mode):
		_open_editor_slot(mode)
		return
	if not _mode_is_startable(mode):
		_open_paywall_for_mode(mode)
		return
	_tutorialOpen = false
	_tutorialMode = false
	_tutorialComplete = false
	_tutorialFailed = false
	demo = false
	_attract = false
	_pendingTap = false
	_touchBoostT = 0.0
	_paywallOpen = false
	_demoCompletion.clear()
	game.infiniteLives = _admin_god_mode_enabled()
	_set_campaign_mode(mode)
	var stage_limit := _campaign_stage_count(mode)
	var unlocked_through := maxi(1, int(profile.get("bestCompletedStage", 0)) + 1)
	var safe_stage := maxi(1, requested_stage)
	if stage_limit > 0:
		safe_stage = clampi(safe_stage, 1, mini(stage_limit, unlocked_through))
	else:
		safe_stage = 1
	var start_z := game.editor_level_base(safe_stage - 1) if game.editorPack != null else float(safe_stage - 1) * C.STAGE_SPAN
	game.start_game(1, start_z)
	if mode == "daily":
		game.continues = 0
	_begin_active_run(mode, 0, 0, safe_stage)
	_begin_first_minute_tracking()

func _start_tutorial_run() -> void:
	_tutorialOpen = false
	_tutorialMode = true
	demo = false
	_attract = false
	_pendingTap = false
	_touchBoostT = 0.0
	_paywallOpen = false
	_demoCompletion.clear()
	game.infiniteLives = _admin_god_mode_enabled()
	_set_campaign_mode("generated")
	game.start_game(1, 0.0)
	_begin_tutorial_tracking()

func _mode_is_startable(mode: String) -> bool:
	if commerce == null:
		return true
	return commerce.mode_is_startable(mode)

func _open_paywall_for_mode(mode: String) -> void:
	if commerce == null:
		return
	var entitlement := commerce.required_entitlement_for_mode(mode)
	_open_paywall(entitlement, "")

func _open_paywall(entitlement: String, message: String = "") -> void:
	_paywallKind = entitlement
	_paywallMessage = message if message != "" or commerce == null else commerce.availability_message()
	_paywallOpen = entitlement != ""
	_optionsOpen = false
	_pendingTap = false
	_request_hud_refresh()

func _open_demo_completion_offer() -> void:
	if commerce == null or not _demoCompletion.open_offer():
		_finish_demo_completion_to_title()
		return
	_open_paywall(
		RicocheyCommerce.ENTITLEMENT_FULL_GAME,
		"DEMO TERMINEE · RECOMPENSE ACQUISE"
	)

func _finish_demo_completion_to_title() -> void:
	_demoCompletion.clear()
	_paywallOpen = false
	_paywallKind = ""
	_paywallMessage = ""
	_pendingTap = false
	_touchBoostT = 0.0
	_reset_onboarding_input()
	game.status = "title"
	game.events.clear()
	_set_campaign_mode(_campaignMode)
	_titleSinceMs = Time.get_ticks_msec()
	_request_hud_refresh()

func _close_paywall() -> void:
	if _demoCompletion.is_offer():
		_finish_demo_completion_to_title()
		return
	_paywallOpen = false
	_paywallKind = ""
	_paywallMessage = ""
	_request_hud_refresh()

func _paywall_product() -> String:
	if commerce == null:
		return ""
	return commerce.product_for_entitlement(_paywallKind)

func _buy_paywall_product() -> void:
	if commerce == null:
		return
	var product := _paywall_product()
	if product == "":
		return
	commerce.purchase_product(product)
	_paywallMessage = commerce.last_message
	if commerce.owns_product(product):
		if _demoCompletion.is_offer():
			_finish_demo_completion_to_title()
		else:
			_paywallOpen = false
			_set_campaign_mode(_campaignMode)

func _restore_store_purchases() -> void:
	if commerce == null:
		return
	commerce.restore_purchases()
	_paywallMessage = commerce.last_message
	if commerce.owns_entitlement(_paywallKind):
		if _demoCompletion.is_offer():
			_finish_demo_completion_to_title()
		else:
			_paywallOpen = false
			_set_campaign_mode(_campaignMode)

func _web_site_covering_game() -> bool:
	if not OS.has_feature("web"):
		return false
	var present = JavaScriptBridge.eval("!!document.getElementById('ricochey-site')", true)
	return bool(present)

# --------------------------------------------------------------- BOUCLE
func _process(dt: float) -> void:
	_demoStepped = false
	if game_center != null:
		game_center.poll()
	_medalToastT = maxf(0.0, _medalToastT - dt)
	_decorFrameCache.clear()   # cache décor valable UNE frame (reste correct si un thème est édité en live)
	_refresh_viewport_layout()
	if String(game.status) in ["title", "intro"]:
		_refresh_daily_if_needed()
	_gather_input(dt)
	_track_local_boost_input()
	# TEST DEPUIS L'ÉDITEUR : dès que le run se termine (fin de partie ou section franchie),
	# retour AUTO à l'éditeur, contexte restauré à l'identique (caméra/outil/sélection).
	if _editor != null and _editor.test_mode and not _editor.active:
		# FANTÔME : trace de la balle enregistrée pendant le test (dessinée ensuite dans l'éditeur)
		if game.status == "playing" and not game.balls.is_empty():
			var gb = game.balls[0]
			if not gb.stuck and (_editor.ghost.is_empty() or Vector3(gb.x, gb.y, gb.z).distance_to(_editor.ghost[_editor.ghost.size() - 1]) > 60.0):
				_editor.ghost.append(Vector3(gb.x, gb.y, gb.z))
				if _editor.ghost.size() > 3000:
					_editor.ghost.pop_front()
		if _editor.test_should_end():
			_editor.resume_from_test(String(game.status) != "gameover" or _editor.test_loses == 0)
	if (game.status == "title" or game.status == "intro") and inp.launch:
		inp.launch = false   # accueil piloté par boutons uniquement
	elif (game.status == "gameover" or game.status == "win") and inp.launch:
		inp.restart = true   # TAP = rejouer (pas de touche R sur iPhone)
		inp.launch = false
	var editing := _editor != null and _editor.active
	var admin_panel_open: bool = _adminPanel != null and _adminPanel.visible
	if _wasEditing and not editing and (_editor == null or not _editor.test_mode):
		_set_campaign_mode(_campaignMode)
	_wasEditing = editing
	if editing or admin_panel_open or _storeCaptureFrozen:
		game.events.clear()   # sim GELÉE (pas de step → pas de purge du champ) : on scrube playerZ à la main
	elif not _demoStepped:
		game.step(dt, inp)
	if _forceBoostShot:
		game.boostFx = true
	audio.set_material(Cosmetics.material(profile, Cosmetics.KIND_PADDLE))
	for ev in game.events:
		_track_stage_metric_event(ev)
		audio.play_event(ev)
		_react_event(ev)                       # particules + shake + squash selon l'event
	_finalize_stage_metrics_if_needed()
	_checkpoint_stage_if_needed()
	_track_onboarding_frame(game.events, dt)
	if game.status != _prevStatus:
		var player_run := not demo and not _tutorialMode and not _adminActive and not (_editor != null and _editor.test_mode)
		if player_run and game.status == "ready" and _prevStatus in ["gameover", "win"]:
			_begin_active_run(_campaignMode, game.score, game.wallsBroken, game.stage())
			_begin_first_minute_tracking()
		elif player_run and game.status == "ready" and _prevStatus in ["playing", "paused"]:
			_refresh_active_checkpoint_lives()
		if _firstMinuteActive:
			match String(game.status):
				"gameover":
					_finish_first_minute_tracking("gameover")
				"win":
					_finish_first_minute_tracking("win")
				"title":
					_finish_first_minute_tracking("quit")
		if _tutorialMode:
			if game.status == "gameover" and not _tutorialSessionFinished:
				_finish_tutorial_tracking("abandoned", true)
			elif game.status == "title":
				if not _tutorialSessionFinished:
					_finish_tutorial_tracking("abandoned")
				_tutorialMode = false
		var telemetry_outcome := LocalTelemetry.terminal_outcome(String(_prevStatus), String(game.status)) if player_run else ""
		if telemetry_outcome != "":
			_record_local_stage_result(telemetry_outcome)
		if player_run and String(game.status) in ["gameover", "win"]:
			_finish_active_run()
		if not demo and not _adminActive and game.status == "gameover" and commerce != null:
			commerce.note_gameover()
		if DemoCompletionFlow.should_arm(player_run, String(game.status), _usingDemoPack):
			_demoCompletion.arm()
			_request_hud_refresh()
		audio.set_music_mode(game.status)  # musique titre uniquement
		_prevStatus = game.status
	if _env != null:
		_env.glow_enabled = true
	_update_particles(dt)
	# Boost : FOV total >= 120°. On rapproche la caméra à chaque frame pour garder le tunnel plein cadre,
	# donc pas de bords noirs malgré le grand angle.
	cam.keep_aspect = Camera3D.KEEP_HEIGHT   # PLEIN ÉCRAN fit-hauteur — NE PLUS JAMAIS toucher (cadre noir sinon)
	var basefov := rad_to_deg(2.0 * atan(float(C.HALF_H) / C.FOCAL) * FOV_WIDEN)
	var boost_fov_goal := 104.0 if _reducedFx else BOOST_FOV_DEG
	var boostTarget := maxf(boost_fov_goal - basefov, 0.0) if game.boostFx else 0.0
	_boostFov += (boostTarget - _boostFov) * (1.0 - exp(-dt * 6.0))   # lerp exponentiel (frame-rate safe)
	# CAMÉRA : punch de FOV au hit-stop (franc) + boost (doux) + screen-shake.
	var hit_fov := game.hitStopT * (24.0 if _reducedFx else 90.0)
	var activeFov := clampf(basefov + hit_fov + _boostFov, 45.0, 128.0)
	cam.projection = Camera3D.PROJECTION_PERSPECTIVE
	cam.fov = activeFov
	var camZNow := (float(C.HALF_H) * S) / tan(deg_to_rad(activeFov) * 0.5)
	cam.rotation = Vector3.ZERO   # vue de JEU = regard -Z (annule la rotation de la vue titre)
	_shakeT = maxf(0.0, _shakeT - dt)
	_flashT = maxf(0.0, _flashT - dt)
	_loseFlashT = maxf(0.0, _loseFlashT - dt)
	if _shakeT > 0.0 and not _reducedFx:
		cam.position = Vector3(randf_range(-1.0, 1.0) * _shakeT * 0.25, randf_range(-1.0, 1.0) * _shakeT * 0.25, camZNow)
	else:
		cam.position = Vector3(0, 0, camZNow)   # CAMÉRA FIXE au centre (écran stable, app iOS portrait)
	_hud.demo = demo
	_hud.editor_active = _editor != null and _editor.active
	_hud.admin_available = _adminPanel != null
	_hud.admin_active = _adminActive
	_hud.campaign_mode = _campaignMode
	_hud.official_count = _authored_level_count(_officialPack)
	_hud.generated_count = _pack_level_count(_generatedPack)
	_hud.personal_count = _authored_level_count(_personalPack)
	_hud.options_open = _optionsOpen
	_hud.data_options_open = _dataOptionsOpen
	_hud.local_telemetry_enabled = _localTelemetry.is_enabled()
	_hud.local_telemetry_count = _localTelemetry.event_count()
	_localTelemetryStatusT = maxf(0.0, _localTelemetryStatusT - dt)
	if _localTelemetryStatusT <= 0.0:
		_localTelemetryStatus = ""
	_hud.local_telemetry_status = _localTelemetryStatus
	_hud.difficulty = game.difficulty
	_hud.render_quality = _renderQuality
	_hud.touch_controls = _touchControls
	_hud.reduced_fx = _reducedFx
	_hud.color_mode = _colorMode
	_hud.hud_size = _hudSize
	_hud.sound_enabled = not bool(profile.get("muted", false))
	_hud.haptics_enabled = _hapticsEnabled
	_hud.touch_mode = _touchMode
	_hud.touch_boost_active = _touchBoostT > 0.0
	_hud.game_layout_mode = _layoutMode
	_hud.layout_toggle_visible = _layout_switch_visible()
	_hud.tutorial_open = _tutorialOpen
	_hud.tutorial_mode = _tutorialMode
	_hud.tutorial_step = _tutorialStep
	_hud.tutorial_complete = _tutorialComplete
	_hud.tutorial_failed = _tutorialFailed
	_hud.tutorial_elapsed_ms = _tutorialElapsedMs
	_hud.onboarding_summary = _onboardingSummary
	_sync_progression_hud()
	if commerce != null:
		_hud.full_game_unlocked = commerce.has_full_game()
		_hud.editor_unlocked = commerce.has_level_editor()
		_hud.free_stage_count = RicocheyCommerce.FREE_STAGE_COUNT
		_hud.store_message = commerce.last_message
		_hud.paywall_open = _paywallOpen
		_hud.paywall_kind = _paywallKind
		_hud.paywall_message = _paywallMessage
	# FPS visible en ÉDITEUR, en DÉMO et EN JEU (demande David) — jamais sur l'écran titre (build affiché là)
	_hud.show_fps = _fpsFlag or _hud.editor_active or demo or String(game.status) in ["ready", "playing", "paused"]
	# FOND : NEUTRE et FIXE, partout (David : « pas de changement du tout »). La couleur appartient aux
	# MURS (décor par position) ; le fond/ambiant ne cycle plus et ne bascule plus au passage d'un niveau
	# → la boule ne reflète QUE son environnement réel, jamais la couleur du niveau suivant.
	if _env != null:
		_env.background_color = Color(0.02, 0.02, 0.05)
		_env.ambient_light_color = Color(0.11, 0.12, 0.16)
	_update_ball()
	_build_world()
	_draw_shadows()
	_draw_specular()
	_update_paddle3d()
	# ÉCRAN TITRE : vue à l'épaule d'une grosse bille (APRÈS _update_ball qui sinon la cacherait au titre).
	if (game.status == "title" or game.status == "intro") and not demo and not editing:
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
	if editing:
		_update_editor_frame(dt)
	elif _editor3d != null:
		_editor3d.update(dt)   # éditeur FERMÉ (test/jeu) : update masque les gizmos (sinon overlay GELÉ à l'écran)

## Frame d'édition : on reste dans la VUE DE JEU (caméra droite déjà calée ci-dessus). On cache la bille
## et la raquette (couloir propre), on lit le scrub clavier desktop et on met à jour la couche 3D live.
func _update_editor_frame(dt: float) -> void:
	var kdir := 0
	if Input.is_key_pressed(KEY_UP): kdir = 1
	elif Input.is_key_pressed(KEY_DOWN): kdir = -1
	_editor.scrub_key = kdir
	if _ball != null: _ball.visible = false
	if _paddleMesh != null: _paddleMesh.visible = false
	if _paddleGlass != null: _paddleGlass.visible = false
	if _editor3d != null:
		_editor3d.update(dt)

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
	var t := clampf(1.0 - zr / (_drawH if _drawH > 0.0 else DRAW), 0.0, 1.0)
	return maxf(t * t, _fadeFloor)

func _farK(zr: float, feather: float = 1800.0) -> float:
	var h := _drawH if _drawH > 0.0 else DRAW
	return clampf((h - zr) / maxf(1.0, feather), 0.0, 1.0)

# accumulateurs (au lieu d'immediate-mode direct → on émet seulement si non vide, pas d'erreur surface)
func _fq(a: Vector3, b: Vector3, c: Vector3, d: Vector3, col: Color) -> void:
	_fv.append(a); _fc.append(col); _fv.append(b); _fc.append(col); _fv.append(c); _fc.append(col)
	_fv.append(a); _fc.append(col); _fv.append(c); _fc.append(col); _fv.append(d); _fc.append(col)
func _tfq(a: Vector3, b: Vector3, c: Vector3, d: Vector3, col: Color) -> void:   # quad fill TRANSPARENT
	_tv.append(a); _tc.append(col); _tv.append(b); _tc.append(col); _tv.append(c); _tc.append(col)
	_tv.append(a); _tc.append(col); _tv.append(c); _tc.append(col); _tv.append(d); _tc.append(col)
## Router fill : alpha < 1 → mesh TRANSPARENT. L'alpha vertex est IGNORÉ par le mesh opaque _fills :
## le « fondu » des murs franchis ne fondait RIEN → mur 100 % plein collé au plan raquette que la
## balle semblait crever à chaque rebond (LA « triche » signalée en démo — la sim n'a jamais triché).
func _wq(a: Vector3, b: Vector3, c: Vector3, d: Vector3, col: Color) -> void:
	if col.a >= 0.999:
		_fq(a, b, c, d, col)
	else:
		_tfq(a, b, c, d, col)
func _loop(pts: Array, col: Color) -> void:
	for i in range(pts.size()):
		_lv.append(pts[i]); _lc.append(col); _lv.append(pts[(i + 1) % pts.size()]); _lc.append(col)
func _seg(a: Vector3, b: Vector3, col: Color) -> void:
	_lv.append(a); _lc.append(col); _lv.append(b); _lc.append(col)
func _front_p(p: Vector3, amount := 0.9) -> Vector3:
	return p + Vector3(0.0, 0.0, amount * S)
## Trait ÉPAIS = quad additif brillant (perpendiculaire dans le plan écran). half = demi-épaisseur monde.
func _seg_thick(a: Vector3, b: Vector3, col: Color, half: float) -> void:
	var dir := b - a
	var perp := Vector3(-dir.y, dir.x, 0.0)
	if perp.length() < 1e-5:
		perp = Vector3(0.0, -dir.z, dir.y)
	if perp.length() < 1e-5:
		return
	perp = perp.normalized() * half
	_fxq(a - perp, a + perp, b + perp, b - perp, col)
func _crack_seg(a: Vector3, b: Vector3, groove: Color, glow: Color, half := 0.018) -> void:
	var aa := _front_p(a)
	var bb := _front_p(b)
	_seg_thick(aa, bb, Color(glow.r, glow.g, glow.b, glow.a * 0.36), half * 2.8)
	_seg_thick(aa, bb, glow, half)
	_seg(aa, bb, groove)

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
	if _specMesh == null or _specGeometry == null:
		return
	_specGeometry.clear_surfaces()
	if game.status == "title" or game.status == "intro" or game.balls.is_empty():
		return
	var b = game.balls[0]
	var zr: float = b.z - game.playerZ
	if zr <= 0.0 or zr > DRAW:
		return
	var r := float(C.BALL_R)
	var gx: float = b.x + sin(game.time * 1.3) * r * 0.32
	var gy: float = b.y - r * 0.4
	var gzr := zr - r * 1.15
	var sr := r * 0.42
	var c := Color(2.6, 2.8, 3.2, 0.95)
	var ce := Color(2.6, 2.8, 3.2, 0.0)
	var ctr := _p3(gx, gy, gzr)
	var im := _specGeometry
	im.surface_begin(Mesh.PRIMITIVE_TRIANGLES)
	for i in range(10):
		var a0 := TAU * float(i) / 10.0
		var a1 := TAU * float(i + 1) / 10.0
		im.surface_set_color(c); im.surface_add_vertex(ctr)
		im.surface_set_color(ce); im.surface_add_vertex(_p3(gx + sr * cos(a0), gy + sr * sin(a0), gzr))
		im.surface_set_color(ce); im.surface_add_vertex(_p3(gx + sr * cos(a1), gy + sr * sin(a1), gzr))
	im.surface_end()

## OMBRES DE CONTACT : blobs sombres dégradés sur le SOL, sous la balle et les obstacles → grounding 3D.
func _draw_shadows() -> void:
	if _shadowMesh == null or _shadowGeometry == null:
		return
	_shadowGeometry.clear_surfaces()
	if game.status == "title" or game.status == "intro" or game.balls.is_empty():
		return
	var HH := float(C.HALF_H)
	var verts: Array = []
	for b in game.balls:
		_collect_blob(verts, b.x, maxf(0.0, b.z - game.playerZ), b.y, HH, C.BALL_R * 1.15)
	if _renderQuality != RENDER_QUALITY_WEAK:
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
		return
	var im := _shadowGeometry
	im.surface_begin(Mesh.PRIMITIVE_TRIANGLES)
	for v in verts:
		im.surface_set_color(v[1])
		im.surface_add_vertex(v[0])
	im.surface_end()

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
	# clamp anti-SATURATION : rebonds rapides successifs ne blanchissent plus la paroi (règle « pas de wash »)
	var c0 := Color(minf(col.r, 3.0), minf(col.g, 3.0), minf(col.b, 3.0), a)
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

## LIGNE D'ARRIVÉE : arche à DAMIER noir/blanc sur les 4 parois (bande de 2 rangées, façon course)
## + arêtes HDR qui pulsent. Aucune collision : on la FRANCHIT, et la franchir = victoire (cœur).
func _finish3d(zr: float, HW: float, HH: float) -> void:
	var nk := clampf((zr - 10.0) / 80.0, 0.0, 1.0)
	if nk <= 0.001:
		return
	var fd := _fade(zr)
	var band := 45.0                    # profondeur d'UNE rangée de damier (2 rangées = 90)
	var wcol := Color(0.92, 0.93, 0.95, nk)
	var kcol := Color(0.05, 0.05, 0.07, nk)
	var n := 10
	for r in range(2):
		var z0 := zr + band * r
		var z1 := z0 + band
		for i in range(n):
			var t0 := float(i) / n
			var t1 := float(i + 1) / n
			var cchk := wcol if (i + r) % 2 == 0 else kcol
			var cchk2 := kcol if (i + r) % 2 == 0 else wcol
			# sol + plafond (damier le long de x) — DÉCOLLÉS de 4 unités des parois (zéro z-fighting)
			_wq(_p3(-HW + 2.0 * HW * t0, HH - 4.0, z0), _p3(-HW + 2.0 * HW * t1, HH - 4.0, z0), _p3(-HW + 2.0 * HW * t1, HH - 4.0, z1), _p3(-HW + 2.0 * HW * t0, HH - 4.0, z1), cchk)
			_wq(_p3(-HW + 2.0 * HW * t0, -HH + 4.0, z0), _p3(-HW + 2.0 * HW * t1, -HH + 4.0, z0), _p3(-HW + 2.0 * HW * t1, -HH + 4.0, z1), _p3(-HW + 2.0 * HW * t0, -HH + 4.0, z1), cchk2)
			# parois gauche/droite (damier le long de y)
			_wq(_p3(-HW + 4.0, -HH + 2.0 * HH * t0, z0), _p3(-HW + 4.0, -HH + 2.0 * HH * t1, z0), _p3(-HW + 4.0, -HH + 2.0 * HH * t1, z1), _p3(-HW + 4.0, -HH + 2.0 * HH * t0, z1), cchk)
			_wq(_p3(HW - 4.0, -HH + 2.0 * HH * t0, z0), _p3(HW - 4.0, -HH + 2.0 * HH * t1, z0), _p3(HW - 4.0, -HH + 2.0 * HH * t1, z1), _p3(HW - 4.0, -HH + 2.0 * HH * t0, z1), cchk2)
	# arêtes lumineuses qui PULSENT aux deux bords de l'arche
	var pk := (0.65 + 0.35 * sin(game.time * 3.0)) * fd * nk
	for zz in [zr, zr + band * 2.0]:
		_loop([_p3(-HW, -HH, zz), _p3(HW, -HH, zz), _p3(HW, HH, zz), _p3(-HW, HH, zz)], Color(2.6 * pk, 2.6 * pk, 2.8 * pk, nk))

func _build_world() -> void:
	_fv.clear(); _fc.clear(); _tv.clear(); _tc.clear(); _lv.clear(); _lc.clear()
	_xv.clear(); _xc.clear()
	_av.clear(); _ac.clear()
	# ÉDITEUR : horizon de rendu ÉTENDU + plancher de fade — reculer pour prendre du champ ne fait
	# plus DISPARAÎTRE les objets (retour David), et ils restent lisibles au loin (pas noyés de noir).
	var _editing_h := _editor != null and _editor.active
	# ÉDITION : horizon = TOUT LE NIVEAU (revenir au début ne fait plus disparaître les objets posés
	# loin devant — 2e signalement David). Le couloir lui-même s'arrête plus tôt (perf) : les objets
	# lointains flottent dans la pénombre avec le plancher de fade, c'est voulu (vue d'ensemble).
	_drawH = maxf(DRAW * 2.4, game.editor_span() + 600.0) if _editing_h else _render_depth()
	_fadeFloor = 0.3 if _editing_h else 0.0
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
	while z < _drawH:
		if z >= 1.0:
			var a := clampf((_drawH - z) / (_drawH * 0.42), 0.0, 1.0) * 0.9
			a *= clampf((z - 260.0) / 650.0, 0.0, 1.0)   # FADE les anneaux PROCHES → plus de cadre blanc au bord de l'écran
			if a > 0.01:
				_loop([_p3(-hw, -hh, z), _p3(hw, -hh, z), _p3(hw, hh, z), _p3(-hw, hh, z)], Color(nn.r, nn.g, nn.b, a))
		z += RING_SPACING
	var ec := Color(nn.r, nn.g, nn.b, 0.55)
	for cr in [[-hw, -hh], [hw, -hh], [hw, hh], [-hw, hh]]:
		_seg(_p3(cr[0], cr[1], 300.0), _p3(cr[0], cr[1], DRAW), ec)   # arêtes démarrent PLUS LOIN (pas de coin blanc proche)

	for w in game.gates:
		var gzr: float = w["z"] - pZ
		if gzr < -40.0 or gzr > _drawH:
			continue
		if w.get("broken"):   # mur CASSABLE détruit → disparu
			continue
		# cleared = validé pour l'avancement, pas supprimé du décor : le mur reste fixe/visible
		# jusqu'à ce que la caméra l'ait réellement dépassé.
		_gate3d(w, gzr, theme)   # gzr RÉEL (peut être négatif) → fondu près caméra dans _gate3d

	for o in game.obstacles:
		if o.get("broken"):
			continue
		var ozr: float = o["z"] - pZ
		if ozr < -OBSTACLE_NEAR_KEEP_Z or ozr > _drawH:
			continue
		var obstacle_active := Level.obstacle_active(o, game.time)
		var ctr := {"x": game.paddle.x, "y": o["y"]} if o.get("track") else Level.obstacle_center(o, game.time)
		_obstacle3d(o, ctr, ozr, _decor_at(float(o["z"])), obstacle_active, false)   # couleur de SA position

	for fn in game.finishes:
		var fzr: float = float(fn["z"]) - pZ
		if fzr < -60.0 or fzr > _drawH:
			continue
		_finish3d(fzr, hw, hh)

	for pw in game.powerups:
		if pw.get("taken"):
			continue
		var wzr: float = pw["z"] - pZ
		if wzr < 0.0 or wzr > _drawH:
			continue
		_powerup3d(pw, wzr)

	for m in game.magnets:
		var mzr: float = m["z"] - pZ
		if mzr < 0.0 or mzr > _drawH:
			continue
		_magnet3d(m, mzr)

	# (la RAQUETTE est dans un mesh DÉDIÉ no_depth_test → toujours ENTIÈREMENT visible, cf _update_paddle3d)
	if game.enemyActive:
		var ezr: float = game.enemyZ - pZ
		if ezr > 0.0 and ezr < DRAW:
			var danger := Accessibility.danger_color(_colorMode)
			_frame(game.enemy.x, game.enemy.y, game.enemy.eff_hw(), game.enemy.eff_hh(), ezr, Color(danger.r * 3.2, danger.g * 3.2, danger.b * 3.2, 0.95))

	# ACCÉLÉRATION : traînées lumineuses qui FILENT sur les côtés/sol vers la caméra (centre
	# DÉGAGÉ, on voit le couloir) → vraie sensation de vitesse 3D. + coup de FOV (cf _process).
	if game.boostFx:
		var boost_count := 12 if _renderQuality == RENDER_QUALITY_WEAK else 36
		for bi in range(boost_count):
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
	var dust_count := 8 if _renderQuality == RENDER_QUALITY_WEAK else 40
	for di in range(dust_count):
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
		if age < 0.0 or age > 0.58:
			continue
		_alive.append(sh)
		var szr: float = float(sh["z"]) - pZ
		if szr < 0.0 or szr > DRAW:
			continue
		var rad: float = 20.0 + age * 760.0
		var k: float = 1.0 - age / 0.58
		var sc: Color = sh["col"]
		var ring: Array = []
		var shock_n := 20
		for ri in range(shock_n):
			var ang := TAU * float(ri) / float(shock_n)
			ring.append(_p3(float(sh["x"]) + rad * cos(ang), float(sh["y"]) + rad * sin(ang), szr))
		for ri in range(ring.size()):
			_seg_thick(ring[ri], ring[(ri + 1) % ring.size()], Color(sc.r, sc.g, sc.b, k * 0.34), float(sh.get("thick", 0.020)))
		_loop(ring, Color(sc.r, sc.g, sc.b, k * 0.82))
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
			var halo_n := 8
			for hi in range(halo_n):
				var ang2 := TAU * float(hi) / float(halo_n) + game.time * 1.5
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
				var reticle_n := 20
				for ri in range(reticle_n):
					var ang := TAU * float(ri) / float(reticle_n)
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

	# (GOD-RAYS retirés : le « soleil » radial autour du trou faisait aide-à-la-visée + look naff — David.)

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
	# FLASH DANGER de perte de vie : rouge standard, orange en palette assistée.
	if _loseFlashT > 0.0:
		var lk: float = clampf(_loseFlashT / 0.30, 0.0, 1.0)
		var danger_flash := Accessibility.danger_color(_colorMode)
		_fxq(_p3(-hw, -hh, 2.5), _p3(hw, -hh, 2.5), _p3(hw, hh, 2.5), _p3(-hw, hh, 2.5), Color(danger_flash.r * 2.4, danger_flash.g * 2.4, danger_flash.b * 2.4, 0.45 * lk))

	# TRAIL coloré de la bille (segments HDR qui s'estompent)
	if _trail.size() >= 2:
		var stage_trail := Color.from_hsv(fmod(float(maxi(1, game.stage()) - 1) * 0.137 + 0.58 + game.time * 0.1, 1.0), 0.8, 1.0)
		var tcol := Cosmetics.trail_color(profile, stage_trail)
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
	var imf := _fillsGeometry
	imf.clear_surfaces()
	if _fv.size() > 0:
		imf.surface_begin(Mesh.PRIMITIVE_TRIANGLES)
		for i in range(_fv.size()):
			imf.surface_set_color(_fc[i]); imf.surface_add_vertex(_fv[i])
		imf.surface_end()
	var imt := _transparentGeometry
	imt.clear_surfaces()
	if _tv.size() > 0:
		imt.surface_begin(Mesh.PRIMITIVE_TRIANGLES)
		for i in range(_tv.size()):
			imt.surface_set_color(_tc[i]); imt.surface_add_vertex(_tv[i])
		imt.surface_end()
	var iml := _linesGeometry
	iml.clear_surfaces()
	if _lv.size() > 0:
		iml.surface_begin(Mesh.PRIMITIVE_LINES)
		for i in range(_lv.size()):
			iml.surface_set_color(_lc[i]); iml.surface_add_vertex(_lv[i])
		iml.surface_end()
	var imx := _fxGeometry
	imx.clear_surfaces()
	if _xv.size() > 0:
		imx.surface_begin(Mesh.PRIMITIVE_TRIANGLES)
		for i in range(_xv.size()):
			imx.surface_set_color(_xc[i]); imx.surface_add_vertex(_xv[i])
		imx.surface_end()
	var ima := _aoGeometry
	ima.clear_surfaces()
	if _av.size() > 0:
		ima.surface_begin(Mesh.PRIMITIVE_TRIANGLES)
		for i in range(_av.size()):
			ima.surface_set_color(_ac[i]); ima.surface_add_vertex(_av[i])
		ima.surface_end()

## DÉCOR du stage selon le PASSAGE THÉMÉ (disco/ice/casino/inferno/storm/void) ou normal.
## Chaque thème = palette + type de sol + néon distincts → les décors VARIENT à mesure qu'on avance.
## Décor LOCAL (au joueur) : accents HUD, bursts, boule — la couleur de ce qui t'ENTOURE.
func _decor() -> Dictionary:
	return _decor_at(game.playerZ)

## LA COULEUR APPARTIENT À LA POSITION (z absolu), PAS au stage courant : chaque mur/segment/obstacle
## est coloré selon SON niveau. Le décor lointain a DÉJÀ sa couleur → RIEN ne bascule au passage d'un
## niveau, et la boule ne reflète que son environnement immédiat (demande David : « pas de changement »).
func _decor_at(z_abs: float) -> Dictionary:
	# ÉCRAN TITRE : palette fixe neon 80s, indépendante du stage atteint ou du dernier game over.
	if game.status == "title" or game.status == "intro":
		return {"rainbow": false, "hue": 0.56, "sat": 0.86, "valK": 0.36, "hueSpeed": 0.0, "hueSpread": 0.18, "floor": "grid", "neon": Color(0.28, 2.4, 3.4)}
	var sHere := game.stage_index_at(z_abs) + 1   # conscient des LONGUEURS PAR NIVEAU du pack éditeur
	if _decorFrameCache.has(sHere):   # cache par frame : ~40 appels/frame (segments+murs+obstacles) → 2-3 calculs
		return _decorFrameCache[sHere]
	var dres := _decor_for_stage(sHere)
	if _reducedFx:
		dres = dres.duplicate()
		dres["strobe"] = false
		dres["hueSpeed"] = minf(float(dres.get("hueSpeed", 0.0)), 0.035)
	_decorFrameCache[sHere] = dres
	return dres

func _decor_for_stage(sHere: int) -> Dictionary:
	var et = game.editor_theme_at(sHere)
	if et != null:
		var eh: float = float(et.get("hue", 0.58))
		var es: float = float(et.get("sat", 0.72))
		var ev: float = float(et.get("valK", 0.48))
		var erainbow := bool(et.get("rainbow", false))
		var n := Color.from_hsv(eh, 0.92, 1.0)
		return {
			"rainbow": erainbow,
			"baseHue": eh,
			"hue": eh,
			"sat": (0.90 if erainbow else es),
			"valK": ev,
			"hueSpeed": (0.22 if erainbow else 0.0),
			"hueSpread": (0.75 if erainbow else 0.06),
			"floor": String(et.get("floor", "grid")),
			"neon": Color(0.55 + n.r * 2.7, 0.55 + n.g * 2.7, 0.55 + n.b * 2.7),
			"strobe": String(et.get("light", "normal")) == "strobe",
		}
	var pt = Level.passage_theme_of(sHere)
	# PASSAGES DYNAMIQUES (tous les 5, hors boss/morph) : ambiance dédiée, PRIORITAIRE sur la couleur
	# du stage. On garde ces ambiances signature demandées par David (disco/glace/casino/inferno/tempête/void).
	if pt != null:
		match pt:
			"disco":   return {"rainbow": true,  "baseHue": 0.58,    "sat": 0.95, "valK": 0.55, "hueSpeed": 0.5,  "hueSpread": 1.0,  "floor": "disco",  "neon": Color(2.8, 2.2, 3.4)}
			"ice":     return {"rainbow": false, "hue": 0.55,       "sat": 0.30, "valK": 0.72, "hueSpeed": 0.0,  "hueSpread": 0.0,  "floor": "ice",    "neon": Color(2.6, 3.2, 3.6)}
			"casino":  return {"rainbow": false, "hue": 0.13,       "sat": 0.86, "valK": 0.72, "hueSpeed": 0.0,  "hueSpread": 0.0,  "floor": "casino", "neon": Color(3.4, 2.6, 0.7)}
			"inferno": return {"rainbow": false, "hue": 0.03,       "sat": 0.92, "valK": 0.46, "hueSpeed": 0.0,  "hueSpread": 0.04, "floor": "lava",   "neon": Color(3.4, 1.1, 0.25)}
			"storm":   return {"rainbow": false, "hue": 0.60,       "sat": 0.45, "valK": 0.36, "hueSpeed": 0.0,  "hueSpread": 0.05, "floor": "grid",   "neon": Color(2.4, 2.8, 3.6), "strobe": true}
			"void":    return {"rainbow": false, "hue": 0.78,       "sat": 0.65, "valK": 0.22, "hueSpeed": 0.02, "hueSpread": 0.10, "floor": "stars",  "neon": Color(2.4, 1.6, 3.4)}
	# STAGES NORMAUX : 50 COULEURS DISTINCTES, démarrant au BLEU (level 1 = titre). Pas de palette figée
	# de 6 : on parcourt TOUT le cercle chromatique via le nombre d'or (dispersion optimale) pour que
	# chacun des 50 niveaux ait sa teinte sans répétition. Cosmétique only (pas de gameplay/golden).
	var sN := sHere
	# Bleu du titre (0.58) au stage 1, puis avance par pas ∝ nombre d'or (0.618) → 50 teintes bien espacées.
	var hue: float = fmod(0.58 + float(sN - 1) * 0.61803398, 1.0)
	var sat: float = 0.62 + 0.34 * absf(sin(float(sN) * 1.27))                  # pastel ↔ vif selon le stage
	var valK: float = 0.34 + 0.28 * absf(sin(float(sN) * 0.73 + 1.1))          # sombre ↔ clair selon le stage
	# ANTI-MARRON : une teinte orange/jaune (0..0.17) SOMBRE et désaturée vire au MARRON (boueux, moche).
	# Dans cette plage on FORCE le vif (haute saturation + valeur) → orange/or franc, jamais marron.
	if hue < 0.17:
		sat = maxf(sat, 0.90)
		valK = maxf(valK, 0.66)
	# PALIERS (10/20/30/40/50) : la couleur BOUCLE en arc-en-ciel pendant tout le niveau (effet milestone).
	var milestone: bool = sN % 10 == 0
	var floors := ["grid", "checker_soft", "stars", "casino", "ice"]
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
	if _reducedFx:
		valMul = 0.72 if lm == "dark" else 0.88
	elif lm == "pulse":
		valMul = 0.65 + 0.35 * sin(t * 3.0)
	elif lm == "strobe" or d.get("strobe", false):
		valMul = 1.0 if int(t * 12.0) % 2 == 0 else 0.35
	elif lm == "dark":
		valMul = 0.60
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
		# COULEUR PAR POSITION : chaque segment prend le décor de SON z absolu → un mur du niveau 7 est
		# de la couleur du niveau 7, visible de loin, et RIEN ne bascule quand on franchit la frontière.
		var sd := _decor_at(pZ + (za + zb) * 0.5)
		var sat: float = sd["sat"]
		var valK: float = sd["valK"]
		var df := (za + zb) * 0.5 / DRAW
		# FOG / PROFONDEUR : plus c'est LOIN, plus c'est FONCÉ (le fond se fond dans le noir). Courbe douce
		# (pas de bandes) → on sent la profondeur du couloir, comme demandé.
		var dsh := 0.22 + 0.78 * pow(clampf(1.0 - df, 0.0, 1.0), 0.9)
		var hue: float
		if sd["rainbow"]:
			hue = fmod(float(sd["baseHue"]) + t * float(sd["hueSpeed"]) + df * float(sd["hueSpread"]) + 1.0, 1.0)
		else:
			hue = fmod(float(sd["hue"]) + df * float(sd["hueSpread"]) + t * float(sd["hueSpeed"]) + 1.0, 1.0)
		var v := dsh * valMul * valK
		var cs := Color.from_hsv(hue, sat, v)
		var cc := Color.from_hsv(hue, sat * 0.92, v * 0.50)
		_fq(_p3(-HW, -HH, za), _p3(HW, -HH, za), _p3(HW, -HH, zb), _p3(-HW, -HH, zb), cc)   # plafond
		_fq(_p3(-HW, -HH, za), _p3(-HW, HH, za), _p3(-HW, HH, zb), _p3(-HW, -HH, zb), cs)   # gauche
		_fq(_p3(HW, -HH, za), _p3(HW, HH, za), _p3(HW, HH, zb), _p3(HW, -HH, zb), cs)        # droite
		_floor_seg(sd, za, zb, pZ, HW, HH, valMul * dsh, t, hue)
		_rim_light_segs(za, zb, HW, HH, sd)
		_ao_corners(za, zb, HW, HH)
	# cap du fond : décor de LÀ-BAS (l'horizon a déjà la couleur du niveau qu'on y voit)
	var fd := _decor_at(pZ + DRAW)
	var farHue := fmod((float(fd.get("baseHue", fd.get("hue", 0.6))) if fd.get("rainbow") else float(fd.get("hue", fd.get("baseHue", 0.6)))) + t * float(fd.get("hueSpeed", 0.0)), 1.0)
	_fq(_p3(-HW, -HH, DRAW), _p3(HW, -HH, DRAW), _p3(HW, HH, DRAW), _p3(-HW, HH, DRAW), Color.from_hsv(farHue, float(fd["sat"]) * 0.75, 0.16 * valMul))
	# (cadre proche néon retiré : « cadre blanc » moche autour de l'écran, signalé par David)

## Sol d'un segment, STYLE selon le thème (damier disco / glace scintillante / lave glowante / etc.).
func _floor_seg(d: Dictionary, za: float, zb: float, pZ: float, HW: float, HH: float, baseV: float, t: float, hue: float) -> void:
	var ringIdx := int(floor((pZ + (za + zb) * 0.5) / RING_SPACING))
	var fm: String = d["floor"]
	var nx := 6
	# STYLES DE SOL (option « Sol » du thème) : tous restent dans LA teinte du niveau (pas de saut de
	# couleur) — seuls contraste, luminosité, motif et accents changent. Choix d'auteur par niveau.
	var vHi := 0.50; var vLo := 0.16; var satK := 0.82; var sparkStep := 4
	match fm:
		"disco":        satK = 0.95; sparkStep = 99             # dancefloor : couleurs vives, pas de sparkle
		"checker_soft": vHi = 0.34; vLo = 0.24; sparkStep = 8   # damier doux, presque uni
		"ice":          vHi = 0.64; vLo = 0.48; satK = 0.28; sparkStep = 2   # banquise claire qui scintille
		"casino":       vHi = 0.58; vLo = 0.05; satK = 1.0      # cases riches sur noir profond
		"lava":         vHi = 0.13; vLo = 0.07; sparkStep = 99  # dalles sombres, joints en fusion
		"stars":        vHi = 0.055; vLo = 0.03; satK = 0.5; sparkStep = 99  # nuit étoilée (étoiles à part)
	var fsat: float = float(d.get("sat", 0.8))
	for cxi in range(nx):
		var fx0 := -HW + 2.0 * HW * cxi / nx
		var fx1 := -HW + 2.0 * HW * (cxi + 1) / nx
		var checker := (cxi + ringIdx) % 2 == 0
		var chue := hue
		var vTile := (vHi if checker else vLo)
		if fm == "disco":   # PISTE DE DANSE : les dalles changent de couleur par PAS (~2 beats/s),
			# certaines FLASHENT sur le beat puis retombent — du strobo de dancefloor, pas un fondu.
			var beat := int(floor(t * 2.4))
			var frac := t * 2.4 - float(beat)
			var rr := (cxi * 31 + ringIdx * 17 + beat * 101) % 96
			chue = fposmod(hue + float(rr % 8) / 8.0, 1.0)
			vTile = 0.26 + 0.22 * float(rr % 3)          # 3 niveaux de base → damier vivant
			if rr % 4 == 0:
				vTile = 0.95 - 0.42 * frac               # flash qui retombe pendant le beat
		var col := Color.from_hsv(chue, fsat * satK, vTile * baseV)
		if not game.balls.is_empty():   # RIPPLE : le sol s'illumine en néon sous/autour de la bille
			var _bb = game.balls[0]
			var _dx: float = (fx0 + fx1) * 0.5 - _bb.x
			var _dz: float = (za + zb) * 0.5 - (_bb.z - pZ)
			var _k: float = clampf(1.0 - sqrt(_dx * _dx + _dz * _dz) / 300.0, 0.0, 1.0)
			if _k > 0.01:
				var _nn: Color = d["neon"]
				col = Color(col.r + _nn.r * 0.42 * _k, col.g + _nn.g * 0.42 * _k, col.b + _nn.b * 0.42 * _k)
		if checker and (cxi * 7 + ringIdx * 13) % sparkStep == 0:
			var gx := (fx0 + fx1) * 0.5; var gz := (za + zb) * 0.5
			_seg(_p3(gx - 4, HH - 3, gz), _p3(gx + 4, HH - 3, gz), Color.from_hsv(hue, fsat * 0.4, 0.9 * baseV))
		if fm == "stars" and (cxi * 11 + ringIdx * 17) % 3 != 0:   # étoiles : points quasi blancs épars
			var sx := fx0 + (fx1 - fx0) * (0.15 + 0.7 * float((cxi * 13 + ringIdx * 29) % 10) / 10.0)
			var sz := za + (zb - za) * (0.2 + 0.6 * float((cxi * 31 + ringIdx * 7) % 10) / 10.0)
			var sv := 0.55 + 0.45 * sin(t * 1.4 + float(cxi * 5 + ringIdx * 3))   # scintillement
			_seg(_p3(sx - 3, HH - 3, sz), _p3(sx + 3, HH - 3, sz), Color.from_hsv(hue, 0.15, (0.5 + 0.6 * sv) * baseV))
		if fm == "lava":   # joints en fusion entre les dalles, pulsation lente façon coulée
			var pulse := 0.5 + 0.5 * sin(t * 2.1 + float(ringIdx) * 1.7 + float(cxi) * 0.6)
			var lc := Color.from_hsv(hue, minf(1.0, fsat * 1.05), 1.0)
			var lk := (0.9 + 1.3 * pulse) * baseV
			_seg(_p3(fx0 + 3, HH - 2, za), _p3(fx1 - 3, HH - 2, za), Color(lc.r * lk, lc.g * lk, lc.b * lk))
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
	# VISER LE VRAI PASSAGE (fini « la caméra traverse le plein de force ») : cellule OUVERTE la plus
	# proche du centre pour un mur MULTI, sinon la VRAIE ouverture (gate_openings = source de vérité,
	# multi-trous éditeur inclus) — gate_gap legacy pointait au mauvais endroit sur ces murs.
	var tx := 0.0
	var ty := 0.0
	if best.get("kind") == "multi":
		var cols: int = int(best["gridCols"])
		var rows: int = int(best["gridRows"])
		var tick := Level.tick_of(game.time)
		var HW := float(C.HALF_W)
		var HH := float(C.HALF_H)
		var bd := 1e18
		for cc in range(cols):
			for rr in range(rows):
				if not Level.gate_cell_open(best, cc, rr, tick):
					continue
				var cxx := -HW + 2.0 * HW * (float(cc) + 0.5) / float(cols)
				var cyy := -HH + 2.0 * HH * (float(rr) + 0.5) / float(rows)
				var dd := cxx * cxx + cyy * cyy
				if dd < bd:
					bd = dd
					tx = cxx
					ty = cyy
	else:
		var bd2 := 1e18
		for op in Level.gate_openings(best, game.time, world_dims()):
			var dd2: float = float(op["x"]) * float(op["x"]) + float(op["y"]) * float(op["y"])
			if dd2 < bd2:
				bd2 = dd2
				tx = float(op["x"])
				ty = float(op["y"])
	var wgt := clampf(1.0 - maxf(bz, 0.0) / 750.0, 0.0, 1.0)
	wgt = wgt * wgt   # accentue à l'approche
	return Vector2(tx * S * wgt, -ty * S * wgt)

func world_dims() -> Dictionary:
	return {"HALF_W": float(C.HALF_W), "HALF_H": float(C.HALF_H)}

func _gate3d(w: Dictionary, zr: float, theme: Color) -> void:
	if w.get("brickWall") != null:
		return   # mur de briques : aucun mur marqueur dessiné (fini le « mur derrière »)
	# FONDU near RÉEL : plein à zr>=100, DISPARU à zr<=10 — c.-à-d. AVANT le plan raquette. Un mur
	# ACTIF ne descend jamais sous GATE_MARGIN (120, cap d'avance) → seul un mur FRANCHI fond. Et on
	# dessine au zr RÉEL : fini le mur clampé à zr=0 qui restait collé au plan raquette et que la
	# balle semblait crever à chaque rebond (LA « triche » vue en démo — la sim n'a jamais triché).
	var nearK := clampf((zr - 10.0) / 90.0, 0.0, 1.0)
	nearK *= _farK(zr)
	if nearK <= 0.001:
		return
	var fade := _fade(zr)
	# MUR/PORTE = couleur de SA POSITION (décor de son z) → un mur garde sa couleur, visible de loin,
	# aucune bascule au passage de niveau. Même teinte que les paroies qui l'entourent.
	var d := _decor_at(float(w["z"]))
	var ghue: float = fmod(float(d["baseHue"]) + game.time * float(d.get("hueSpeed", 0.0)), 1.0) if d.get("rainbow") else float(d["hue"])
	var k := clampf(float(d.get("valK", 0.5)) * (0.85 + 0.5 * fade) + 0.14, 0.0, 1.0)
	var fill: Color
	var _gcs := String(w.get("color", ""))   # COULEUR PERSO du mur (éditeur/pipette) : prioritaire sur le décor
	if _gcs != "":
		var gc := Color.html(_gcs)
		var k2 := clampf(0.32 + 0.60 * fade, 0.0, 1.0)   # même ombrage de profondeur que la teinte auto
		fill = Color(gc.r * k2, gc.g * k2, gc.b * k2)
	else:
		fill = Color.from_hsv(ghue, float(d.get("sat", 0.82)), k)
	var HW := float(C.HALF_W)
	var HH := float(C.HALF_H)
	fill.a *= nearK   # fondu near-plane : routé sur le mesh TRANSPARENT par _wq dès que alpha < 1
	if w.get("kind") == "multi":
		var tick := Level.tick_of(game.time)
		var cols: int = int(w["gridCols"]); var rows: int = int(w["gridRows"])
		for cc in range(cols):
			for rr in range(rows):
				if Level.gate_cell_open(w, cc, rr, tick):
					continue
				var x0 := -HW + 2.0 * HW * cc / cols; var x1 := -HW + 2.0 * HW * (cc + 1) / cols
				var y0 := -HH + 2.0 * HH * rr / rows; var y1 := -HH + 2.0 * HH * (rr + 1) / rows
				_wq(_p3(x0, y0, zr), _p3(x1, y0, zr), _p3(x1, y1, zr), _p3(x0, y1, zr), fill)
				_loop([_p3(x0, y0, zr), _p3(x1, y0, zr), _p3(x1, y1, zr), _p3(x0, y1, zr)], Color(1, 1, 1, (0.4 * fade + 0.1) * nearK))
		return
	# MUR = plein MOINS l'union des ouvertures (1 pour un mur simple, N pour un mur multi-ouvertures).
	# On dérive de Level.gate_openings (MÊME source que la collision) → la balle passe pile aux trous.
	var openings := Level.gate_openings(w, game.time, {"HALF_W": HW, "HALF_H": HH})
	var wneon: Color = d["neon"]
	_wall_fill_holes(zr, fill, Color(wneon.r, wneon.g, wneon.b, nearK), openings, fade * nearK, HW, HH, float(w.get("thick", WALL_THICK)))
	if w.get("cassable"):   # mur CASSABLE → fissures en étoile (comme les briques)
		_crack_star(0.0, 0.0, zr, HW * 0.7, HH * 0.7, absf(float(w["z"])) * 0.0007, fade * nearK)

## Remplit un mur plein MOINS des ouvertures rectangulaires (tessellation par bandes horizontales →
## gère plusieurs trous, y compris au milieu, et les recouvrements). Cadre néon autour de chaque trou.
## [xmin,xmax] (Vector2) d'un polygone CONVEXE coupé par la scanline y, ou null si hors forme.
func _poly_xrange(pts: Array, yy: float):
	var xmin := INF
	var xmax := -INF
	for i in range(pts.size()):
		var a: Vector2 = pts[i]
		var b: Vector2 = pts[(i + 1) % pts.size()]
		if (a.y <= yy and b.y >= yy) or (a.y >= yy and b.y <= yy):
			var dy := b.y - a.y
			if absf(dy) < 0.0001:
				xmin = minf(xmin, minf(a.x, b.x))
				xmax = maxf(xmax, maxf(a.x, b.x))
			else:
				var xx: float = a.x + (b.x - a.x) * clampf((yy - a.y) / dy, 0.0, 1.0)
				xmin = minf(xmin, xx)
				xmax = maxf(xmax, xx)
	if xmin == INF:
		return null
	return Vector2(xmin, xmax)

func _wall_fill_holes(zr: float, fill: Color, neon: Color, openings: Array, fade: float, HW: float, HH: float, thick := WALL_THICK) -> void:
	# bornes Y des bandes = bords haut/bas de chaque ouverture + bords du mur
	var ys := [-HH, HH]
	var aabbs: Array = []   # demi-étendues ALIGNÉES par ouverture (rotation incluse) → découpe des bandes
	for op in openings:
		var ab: Vector2 = Level.opening_aabb(op)
		aabbs.append(ab)
		ys.append(clampf(float(op["y"]) - ab.y, -HH, HH))
		ys.append(clampf(float(op["y"]) + ab.y, -HH, HH))
	ys.sort()
	for i in range(ys.size() - 1):
		var y0: float = ys[i]
		var y1: float = ys[i + 1]
		if y1 - y0 < 0.5:
			continue
		var ym := (y0 + y1) * 0.5
		# intervalles X couverts par les ouvertures qui traversent cette bande (triés par début)
		var covers: Array = []
		for oi in range(openings.size()):
			var op: Dictionary = openings[oi]
			var ab: Vector2 = aabbs[oi]
			if float(op["hw"]) <= 0.0 or float(op["hh"]) <= 0.0:
				continue
			if float(op["y"]) - ab.y <= ym and float(op["y"]) + ab.y >= ym:
				covers.append([clampf(float(op["x"]) - ab.x, -HW, HW), clampf(float(op["x"]) + ab.x, -HW, HW)])
		covers.sort_custom(func(a, b): return a[0] < b[0])
		# remplit le COMPLÉMENT des intervalles couverts dans [-HW, HW]
		var cx := -HW
		for iv in covers:
			if iv[0] > cx + 0.5:
				_wq(_p3(cx, y0, zr), _p3(iv[0], y0, zr), _p3(iv[0], y1, zr), _p3(cx, y1, zr), fill)
			cx = maxf(cx, iv[1])
		if HW > cx + 0.5:
			_wq(_p3(cx, y0, zr), _p3(HW, y0, zr), _p3(HW, y1, zr), _p3(cx, y1, zr), fill)
	# OUVERTURES FORMÉES (rond/triangle/losange) : les bandes ci-dessus ont découpé le RECT ENGLOBANT ;
	# on COMBLE l'anneau rect−forme (le mur reprend ses droits) — 16 quads radiaux depuis le contour.
	for oi in range(openings.size()):
		var op: Dictionary = openings[oi]
		if String(op.get("shape", "rect")) == "rect" and float(op.get("rot", 0.0)) == 0.0:
			continue   # rect droit : la découpe par bandes est déjà EXACTE
		# COMBLEMENT AABB−forme par TRAPÈZES scanline : exact pour tout polygone CONVEXE (l'ancienne
		# projection radiale coupait les coins du rect englobant → trous transparents + chevauchements).
		var ab2: Vector2 = aabbs[oi]
		var pts: Array = Level.opening_polygon(op, 24)
		var ox0: float = float(op["x"])
		var oy0: float = float(op["y"])
		var aL: float = ox0 - ab2.x
		var aR: float = ox0 + ab2.x
		var NB := 18
		for bi in range(NB):
			var by0: float = oy0 - ab2.y + 2.0 * ab2.y * float(bi) / float(NB)
			var by1: float = oy0 - ab2.y + 2.0 * ab2.y * float(bi + 1) / float(NB)
			var r0 = _poly_xrange(pts, by0 + 0.02)
			var r1 = _poly_xrange(pts, by1 - 0.02)
			if r0 == null and r1 == null:
				_wq(_p3(aL, by0, zr), _p3(aR, by0, zr), _p3(aR, by1, zr), _p3(aL, by1, zr), fill)
				continue
			if r0 == null:
				r0 = r1
			if r1 == null:
				r1 = r0
			var v0: Vector2 = r0
			var v1: Vector2 = r1
			if minf(v0.x, v1.x) > aL + 0.5:   # côté GAUCHE (trapèze qui suit l'arête)
				_wq(_p3(aL, by0, zr), _p3(v0.x, by0, zr), _p3(v1.x, by1, zr), _p3(aL, by1, zr), fill)
			if maxf(v0.y, v1.y) < aR - 0.5:   # côté DROIT
				_wq(_p3(v0.y, by0, zr), _p3(aR, by0, zr), _p3(aR, by1, zr), _p3(v1.y, by1, zr), fill)
	# ÉPAISSEUR : le mur est un SLAB (profondeur = `thick`, réglable par mur). Chaque ouverture = un TUNNEL.
	var inner := Color(fill.r * 0.5, fill.g * 0.52, fill.b * 0.58, fill.a)     # garde l'alpha (fondu near-plane)
	var inner2 := Color(fill.r * 0.66, fill.g * 0.68, fill.b * 0.74, fill.a)
	for op in openings:
		var hl := maxf(-HW, float(op["x"]) - float(op["hw"]))
		var hr := minf(HW, float(op["x"]) + float(op["hw"]))
		var ht := maxf(-HH, float(op["y"]) - float(op["hh"]))
		var hb := minf(HH, float(op["y"]) + float(op["hh"]))
		if hr - hl > 6.0 and hb - ht > 6.0 and (String(op.get("shape", "rect")) != "rect" or float(op.get("rot", 0.0)) != 0.0):
			# TUNNEL d'une ouverture FORMÉE : manchon polygonal (un quad par segment du contour) + néon
			var spts: Array = Level.opening_polygon(op, 16)
			var innerS := Color(fill.r * 0.58, fill.g * 0.60, fill.b * 0.66, fill.a)
			for i in range(spts.size()):
				var sa: Vector2 = spts[i]
				var sb: Vector2 = spts[(i + 1) % spts.size()]
				_wq(_p3(sa.x, sa.y, zr), _p3(sb.x, sb.y, zr), _p3(sb.x, sb.y, zr + thick), _p3(sa.x, sa.y, zr + thick), innerS)
			var nring: Array = []
			for sp2 in spts:
				nring.append(_p3(sp2.x, sp2.y, zr))
			_loop(nring, Color(neon.r, neon.g, neon.b, (0.75 * fade + 0.2) * neon.a))
			continue
		if hr - hl > 6.0 and hb - ht > 6.0:
			# tunnel : bords avant (zr) → bords arrière (zr+thick). On NE dessine QUE les bords INTÉRIEURS
			# (un bord collé à une paroi du couloir serait coplanaire → z-fighting / clignotement).
			var eps := 3.0
			if ht > -HH + eps:
				_wq(_p3(hl, ht, zr), _p3(hr, ht, zr), _p3(hr, ht, zr + thick), _p3(hl, ht, zr + thick), inner2)   # haut
			if hb < HH - eps:
				_wq(_p3(hl, hb, zr), _p3(hr, hb, zr), _p3(hr, hb, zr + thick), _p3(hl, hb, zr + thick), inner)    # bas
			if hl > -HW + eps:
				_wq(_p3(hl, ht, zr), _p3(hl, hb, zr), _p3(hl, hb, zr + thick), _p3(hl, ht, zr + thick), inner2)   # gauche
			if hr < HW - eps:
				_wq(_p3(hr, ht, zr), _p3(hr, hb, zr), _p3(hr, hb, zr + thick), _p3(hr, ht, zr + thick), inner2)   # droite
			# cadre néon avant (neon.a porte le fondu near-plane)
			_loop([_p3(hl, ht, zr), _p3(hr, ht, zr), _p3(hr, hb, zr), _p3(hl, hb, zr)], Color(neon.r, neon.g, neon.b, (0.75 * fade + 0.2) * neon.a))

## offset local (dx le long de la largeur, dy le long de la hauteur) TOURNÉ de l'angle autour du centre.
func _rp(cx: float, cy: float, dx: float, dy: float, ca: float, sa: float, zr: float) -> Vector3:
	return _p3(cx + dx * ca - dy * sa, cy + dx * sa + dy * ca, zr)

## Pseudo-aléatoire déterministe [0,1) depuis (seed, i) — pour des fissures stables mais irrégulières.
func _hashf(seed: float, i: int) -> float:
	return fmod(absf(sin(seed * 12.9898 + float(i) * 78.233) * 43758.5453), 1.0)

## FISSURES FINES (déterministes) → signalent qu'un élément est CASSABLE. w/h = demi-tailles.
## Sobre : quelques FILS fins sombres, irréguliers, avec un léger coude — pas de toile, pas d'éclat, pas de glow.
func _crack_star(cx: float, cy: float, zr: float, w: float, h: float, seed: float, fade: float, ca := 1.0, sa := 0.0) -> void:
	var groove := Color(0.02, 0.03, 0.05, 0.55 * fade + 0.30)         # fil sombre principal
	var lite := Color(0.85, 0.90, 1.0, 0.10 * fade + 0.06)            # rehaut discret (relief)
	var ofx := sin(seed * 9.0) * w * 0.14                              # départ légèrement décalé du centre
	var ofy := cos(seed * 7.0) * h * 0.14
	for i in range(5):
		var r0 := _hashf(seed, i); var r1 := _hashf(seed, i + 37)
		var ang := TAU * float(i) / 5.0 + (r0 - 0.5) * 0.9             # angles irréguliers
		var ln := 0.55 + 0.4 * r1                                       # longueurs variables
		var eex := ofx + cos(ang) * w * ln
		var eey := ofy + sin(ang) * h * ln
		var kmx := ofx + cos(ang + (r0 - 0.5) * 0.4) * w * ln * 0.5    # léger coude à mi-course (naturel)
		var kmy := ofy + sin(ang + (r0 - 0.5) * 0.4) * h * ln * 0.5
		var a := _front_p(_rp(cx, cy, ofx, ofy, ca, sa, zr))
		var m := _front_p(_rp(cx, cy, kmx, kmy, ca, sa, zr))
		var e := _front_p(_rp(cx, cy, eex, eey, ca, sa, zr))
		_seg(a, m, groove); _seg(m, e, groove)                          # fil fin (1 px), rien d'autre
		_seg(a + Vector3(0.004, 0.004, 0.0), m + Vector3(0.004, 0.004, 0.0), lite)   # rehaut décalé très léger

## CUBE éditeur : vrai bloc 3D (case de grille pleine, look Minecraft). Faces d'épaisseur (z-buffer).
func _cube3d(o: Dictionary, cx: float, cy: float, zr: float, d: Dictionary, fade: float, w: float, h: float) -> void:
	var dep := float(o.get("d", w + h))   # PROFONDEUR Z réglable par obstacle (défaut ≈ taille d'une case)
	var dh: float = fmod((float(d["baseHue"]) if d.get("rainbow") else float(d["hue"])) + game.time * float(d.get("hueSpeed", 0.0)) + 1.0, 1.0)
	var _cs := String(o.get("color", ""))   # COULEUR PAR OBSTACLE : override hex de l'éditeur, sinon teinte du décor
	var col := Color.html(_cs) if _cs != "" else Color.from_hsv(dh, float(d.get("sat", 0.8)), clampf(float(d.get("valK", 0.5)) * 1.18 + 0.08, 0.0, 1.0))
	var f := Color(col.r * (0.4 + 0.6 * fade), col.g * (0.4 + 0.6 * fade), col.b * (0.4 + 0.6 * fade))
	var nn: Color = d["neon"]
	var nk := clampf((zr - 10.0) / 80.0, 0.0, 1.0) * _farK(zr)   # fondu near + apparition lointaine
	if nk <= 0.001:
		return
	var f0 := _p3(cx - w, cy - h, zr); var f1 := _p3(cx + w, cy - h, zr); var f2 := _p3(cx + w, cy + h, zr); var f3 := _p3(cx - w, cy + h, zr)
	var b0 := _p3(cx - w, cy - h, zr + dep); var b1 := _p3(cx + w, cy - h, zr + dep); var b2 := _p3(cx + w, cy + h, zr + dep); var b3 := _p3(cx - w, cy + h, zr + dep)
	_wq(f0, f1, b1, b0, Color(f.r * 0.80, f.g * 0.80, f.b * 0.84, nk))   # face du haut
	_wq(f3, f2, b2, b3, Color(f.r * 0.52, f.g * 0.52, f.b * 0.58, nk))   # face du bas
	_wq(f0, f3, b3, b0, Color(f.r * 0.65, f.g * 0.65, f.b * 0.70, nk))   # face gauche
	_wq(f1, f2, b2, b1, Color(f.r * 0.65, f.g * 0.65, f.b * 0.70, nk))   # face droite
	_wq(f0, f1, f2, f3, Color(f.r, f.g, f.b, nk))                        # face avant (vive)
	_loop([f0, f1, f2, f3], Color(minf(nn.r * 2.0, 3.0), minf(nn.g * 2.0, 3.0), minf(nn.b * 2.0, 3.0), (0.85 * fade + 0.25) * nk))   # arête néon
	if o.get("cassable"):   # cube CASSABLE → fissures
		_crack_star(cx, cy, zr, w, h, absf(float(o["x"])) * 0.013 + float(o["z"]) * 0.0007, fade)

## BOÎTE PIVOTÉE 3 AXES (éditeur) : rendu par la MÊME base que la collision (Level.rot_basis) → le
## visuel colle exactement au volume OBB que la balle percute. 6 faces ombrées + arêtes avant.
func _rotbox3d(o: Dictionary, cx: float, cy: float, zr: float, d: Dictionary, fade: float, w: float, h: float, nearK: float) -> void:
	var od: float = maxf(10.0, float(o.get("d", 200.0)))
	var hd := od * 0.5
	var B := Level.rot_basis(float(o.get("rx", 0.0)), float(o.get("ry", 0.0)), float(o.get("angle", 0.0)))
	var czr := zr + hd
	var dh: float = fmod((float(d["baseHue"]) if d.get("rainbow") else float(d["hue"])) + game.time * float(d.get("hueSpeed", 0.0)) + 1.0, 1.0)
	var _cs := String(o.get("color", ""))
	var col := Color.html(_cs) if _cs != "" else Color.from_hsv(dh, float(d.get("sat", 0.8)), clampf(float(d.get("valK", 0.5)) * 1.18 + 0.08, 0.0, 1.0))
	var f := Color(col.r * (0.4 + 0.6 * fade), col.g * (0.4 + 0.6 * fade), col.b * (0.4 + 0.6 * fade))
	var nn: Color = d["neon"]
	# 8 coins : centre + B·(±w, ±h, ±hd) — indices bit0=x bit1=y bit2=z
	var pts: Array = []
	for i in range(8):
		var lx: float = (w if (i & 1) else -w)
		var ly: float = (h if (i & 2) else -h)
		var lz: float = (hd if (i & 4) else -hd)
		var wp: Vector3 = B * Vector3(lx, ly, lz)
		pts.append(_p3(cx + wp.x, cy + wp.y, czr + wp.z))
	var shades := {"front": 1.0, "back": 0.5, "top": 0.8, "bot": 0.52, "side": 0.65}
	var faces := [
		[0, 1, 3, 2, shades["front"]],   # -z (vers joueur)
		[4, 5, 7, 6, shades["back"]],
		[0, 1, 5, 4, shades["top"]],     # -y (haut écran)
		[2, 3, 7, 6, shades["bot"]],
		[0, 2, 6, 4, shades["side"]],
		[1, 3, 7, 5, shades["side"]],
	]
	for fc in faces:
		var k: float = fc[4]
		_wq(pts[fc[0]], pts[fc[1]], pts[fc[2]], pts[fc[3]], Color(f.r * k, f.g * k, f.b * k, nearK))
	_loop([pts[0], pts[1], pts[3], pts[2]], Color(minf(nn.r * 2.0, 3.0), minf(nn.g * 2.0, 3.0), minf(nn.b * 2.0, 3.0), (0.85 * fade + 0.25) * nearK))
	if o.get("cassable"):   # fissures simples sur la face avant (repère pivoté)
		var dkc := Color(0.02, 0.03, 0.05, (0.5 * fade + 0.28) * nearK)
		_seg(pts[0].lerp(pts[3], 0.18), pts[0].lerp(pts[3], 0.82), dkc)
		_seg(pts[1].lerp(pts[2], 0.22), pts[1].lerp(pts[2], 0.78), dkc)

## FORMES 3D d'obstacle (éditeur) : sphère/cylindre/cône/pyramide — géométrie locale (demi-axes
## w/h/od·½) tournée par la MÊME base que la collision. Ombrage simple par la hauteur locale.
func _shape3d(o: Dictionary, cx: float, cy: float, zr: float, d: Dictionary, fade: float, w: float, h: float, nearK: float, shape: String) -> void:
	var od: float = maxf(10.0, float(o.get("d", 200.0)))
	var hd := od * 0.5
	var B := Level.rot_basis(float(o.get("rx", 0.0)), float(o.get("ry", 0.0)), float(o.get("angle", 0.0)))
	var czr := zr + hd
	var dh: float = fmod((float(d["baseHue"]) if d.get("rainbow") else float(d["hue"])) + game.time * float(d.get("hueSpeed", 0.0)) + 1.0, 1.0)
	var _cs := String(o.get("color", ""))
	var col := Color.html(_cs) if _cs != "" else Color.from_hsv(dh, float(d.get("sat", 0.8)), clampf(float(d.get("valK", 0.5)) * 1.18 + 0.08, 0.0, 1.0))
	var f := Color(col.r * (0.4 + 0.6 * fade), col.g * (0.4 + 0.6 * fade), col.b * (0.4 + 0.6 * fade))
	var nn: Color = d["neon"]
	var P := func(lx: float, ly: float, lz: float) -> Vector3:
		var wp: Vector3 = B * Vector3(lx, ly, lz)
		return _p3(cx + wp.x, cy + wp.y, czr + wp.z)
	var SH := func(ly_norm: float) -> Color:   # ombrage : haut (y local -) clair, bas sombre
		var k := 0.55 + 0.45 * clampf((0.5 - ly_norm * 0.5), 0.0, 1.0)
		return Color(f.r * k, f.g * k, f.b * k, nearK)
	match shape:
		"sphere":
			var LAT := 7
			var LON := 12
			for i in range(LAT):
				var th0 := PI * float(i) / LAT
				var th1 := PI * float(i + 1) / LAT
				for j in range(LON):
					var ph0 := TAU * float(j) / LON
					var ph1 := TAU * float(j + 1) / LON
					var cme := SH.call(-cos((th0 + th1) * 0.5))
					_wq(
						P.call(sin(th0) * cos(ph0) * w, -cos(th0) * h, sin(th0) * sin(ph0) * hd),
						P.call(sin(th0) * cos(ph1) * w, -cos(th0) * h, sin(th0) * sin(ph1) * hd),
						P.call(sin(th1) * cos(ph1) * w, -cos(th1) * h, sin(th1) * sin(ph1) * hd),
						P.call(sin(th1) * cos(ph0) * w, -cos(th1) * h, sin(th1) * sin(ph0) * hd),
						cme)
		"cylinder", "cone":
			var N := 14
			var topK := 0.06 if shape == "cone" else 1.0   # cône : sommet quasi-pointe côté -z (vers le joueur)
			for j in range(N):
				var a0 := TAU * float(j) / N
				var a1 := TAU * float(j + 1) / N
				var shc := SH.call(sin((a0 + a1) * 0.5))
				_wq(
					P.call(cos(a0) * w * topK, sin(a0) * h * topK, -hd),
					P.call(cos(a1) * w * topK, sin(a1) * h * topK, -hd),
					P.call(cos(a1) * w, sin(a1) * h, hd),
					P.call(cos(a0) * w, sin(a0) * h, hd),
					shc)
				# CAP arrière (base, +z) en éventail
				_wq(P.call(0.0, 0.0, hd), P.call(cos(a0) * w, sin(a0) * h, hd), P.call(cos(a1) * w, sin(a1) * h, hd), P.call(0.0, 0.0, hd), Color(f.r * 0.5, f.g * 0.5, f.b * 0.55, nearK))
				if shape == "cylinder":   # CAP avant (-z)
					_wq(P.call(0.0, 0.0, -hd), P.call(cos(a0) * w, sin(a0) * h, -hd), P.call(cos(a1) * w, sin(a1) * h, -hd), P.call(0.0, 0.0, -hd), Color(f.r, f.g, f.b, nearK))
		"pyramid":
			var apex: Vector3 = P.call(0.0, 0.0, -hd)   # pointe vers le joueur
			var bc := [P.call(-w, -h, hd), P.call(w, -h, hd), P.call(w, h, hd), P.call(-w, h, hd)]
			var shp := [SH.call(-1.0), SH.call(0.3), SH.call(1.0), SH.call(0.3)]
			for j in range(4):
				_wq(apex, bc[j], bc[(j + 1) % 4], apex, shp[j])
			_wq(bc[0], bc[1], bc[2], bc[3], Color(f.r * 0.5, f.g * 0.5, f.b * 0.55, nearK))
	# arête néon : contour à mi-hauteur (équateur/base) pour la lisibilité au loin
	var ring: Array = []
	for j in range(12):
		var a := TAU * float(j) / 12.0
		ring.append(P.call(cos(a) * w, sin(a) * h, (hd if shape != "sphere" else 0.0)))
	_loop(ring, Color(minf(nn.r * 1.7, 3.0), minf(nn.g * 1.7, 3.0), minf(nn.b * 1.7, 3.0), (0.6 * fade + 0.18) * nearK))

func _obstacle3d(o: Dictionary, ctr: Dictionary, zr: float, d: Dictionary, active := true, broken := false) -> void:
	# FONDU near RÉEL : disparu AVANT le plan raquette (un obstacle ACTIF est capé à GATE_MARGIN=120,
	# donc seul un obstacle FRANCHI/éteint fond) — fini le plein fantôme que la balle semblait crever.
	var nearK := clampf((zr - 10.0) / 80.0, 0.0, 1.0)
	nearK *= _farK(zr)
	if nearK <= 0.001:
		return
	var fade := _fade(maxf(zr, 0.0)) * nearK
	var w := float(o["w"]) / 2.0
	var h := float(o["h"]) / 2.0
	var cx: float = ctr["x"]; var cy: float = ctr["y"]
	var oshape := String(o.get("shape", "box"))
	var orot: bool = float(o.get("rx", 0.0)) != 0.0 or float(o.get("ry", 0.0)) != 0.0 \
		or (bool(o.get("cube", false)) and float(o.get("angle", 0.0)) != 0.0)
	if (orot or oshape != "box") and active and not broken:
		if oshape == "box":
			_rotbox3d(o, cx, cy, zr, d, fade, w, h, nearK)   # boîte pivotée (même base que la collision)
		else:
			_shape3d(o, cx, cy, zr, d, fade, w, h, nearK, oshape)   # sphère/cylindre/cône/pyramide
		return
	if bool(o.get("cube", false)) and active and not broken:
		_cube3d(o, cx, cy, zr, d, fade, w, h)   # CUBE éditeur = vrai bloc 3D (case pleine)
		return
	var ang := deg_to_rad(float(o.get("angle", 0.0)))   # ROTATION (roll écran) ; rebond sur le plan Z inchangé
	var ca := cos(ang); var sa := sin(ang)
	# teinte du décor courant → obstacles cohérents avec l'ambiance
	var dh: float = fmod((float(d["baseHue"]) if d.get("rainbow") else float(d["hue"])) + game.time * float(d.get("hueSpeed", 0.0)) + 1.0, 1.0)
	var nn: Color = d["neon"]
	var sat: float = float(d.get("sat", 0.8))
	var val: float = clampf(float(d.get("valK", 0.5)) * 1.18 + 0.08, 0.0, 1.0)
	var _cs := String(o.get("color", ""))   # COULEUR PAR OBSTACLE : override hex de l'éditeur, sinon teinte du décor
	var col := Color.html(_cs) if _cs != "" else Color.from_hsv(dh, sat, val)
	var f := Color(col.r * (0.4 + 0.6 * fade), col.g * (0.4 + 0.6 * fade), col.b * (0.4 + 0.6 * fade))
	var p0 := _rp(cx, cy, -w, -h, ca, sa, zr); var p1 := _rp(cx, cy, w, -h, ca, sa, zr); var p2 := _rp(cx, cy, w, h, ca, sa, zr); var p3 := _rp(cx, cy, -w, h, ca, sa, zr)
	if broken:
		var core := Color(f.r * 0.62, f.g * 0.62, f.b * 0.62, nearK)
		var hot := Color(minf(col.r * 2.4, 3.0), minf(col.g * 2.4, 3.0), minf(col.b * 2.4, 3.0), 0.85 * fade + 0.25)
		var gap := 0.12
		_wq(_rp(cx, cy, -w, -h, ca, sa, zr), _rp(cx, cy, -w * gap, -h, ca, sa, zr), _rp(cx, cy, -w * 0.18, -h * gap, ca, sa, zr), _rp(cx, cy, -w, -h * 0.18, ca, sa, zr), core)
		_wq(_rp(cx, cy, w * gap, -h, ca, sa, zr), _rp(cx, cy, w, -h, ca, sa, zr), _rp(cx, cy, w, -h * 0.18, ca, sa, zr), _rp(cx, cy, w * 0.18, -h * gap, ca, sa, zr), core)
		_wq(_rp(cx, cy, -w, h * 0.18, ca, sa, zr), _rp(cx, cy, -w * 0.18, h * gap, ca, sa, zr), _rp(cx, cy, -w * gap, h, ca, sa, zr), _rp(cx, cy, -w, h, ca, sa, zr), core)
		_wq(_rp(cx, cy, w * 0.18, h * gap, ca, sa, zr), _rp(cx, cy, w, h * 0.18, ca, sa, zr), _rp(cx, cy, w, h, ca, sa, zr), _rp(cx, cy, w * gap, h, ca, sa, zr), core)
		_loop([p0, p1, p2, p3], hot)
		var seed := absf(float(o["x"])) * 0.017 + absf(float(o["y"])) * 0.013 + float(o["z"]) * 0.0009
		var czr := zr - 1.0   # fissures 1 unité DEVANT le fill → zéro z-fighting/shimmer à distance
		var c0 := _rp(cx, cy, sin(seed * 5.0) * w * 0.18, cos(seed * 6.0) * h * 0.18, ca, sa, czr)
		for i in range(7):
			var a := seed * 3.0 + float(i) * 0.897
			var rx := cos(a) * w * (0.35 + 0.55 * fmod(seed + float(i) * 0.31, 1.0))
			var ry := sin(a) * h * (0.35 + 0.55 * fmod(seed + float(i) * 0.47, 1.0))
			_crack_seg(c0, _rp(cx, cy, rx, ry, ca, sa, czr), Color(0, 0, 0, 0.82), hot, 0.026)
		_crack_seg(_rp(cx, cy, -w * 0.8, -h * 0.8, ca, sa, czr), _rp(cx, cy, w * 0.8, h * 0.8, ca, sa, czr), Color(0, 0, 0, 0.82), hot, 0.026)
		_crack_seg(_rp(cx, cy, w * 0.8, -h * 0.8, ca, sa, czr), _rp(cx, cy, -w * 0.8, h * 0.8, ca, sa, czr), Color(0, 0, 0, 0.82), hot, 0.026)
		return
	if not active:
		# ÉTEINT = visiblement PAS un mur : AUCUN remplissage (l'ancien fill « ghost » partait sur le
		# mesh OPAQUE → barre 100 % pleine que la balle traversait légitimement = « il triche »).
		# Contour + hachures transparentes : on lit « barrière hors tension », la balle peut passer.
		var ghost := Color(col.r * 1.6, col.g * 1.6, col.b * 1.6, (0.35 * fade + 0.12) * nearK)
		_loop([p0, p1, p2, p3], ghost)
		var ins0 := 0.78
		_loop([_rp(cx, cy, -w * ins0, -h * ins0, ca, sa, zr), _rp(cx, cy, w * ins0, -h * ins0, ca, sa, zr), _rp(cx, cy, w * ins0, h * ins0, ca, sa, zr), _rp(cx, cy, -w * ins0, h * ins0, ca, sa, zr)], ghost)
		var hatch := Color(col.r, col.g, col.b, (0.16 * fade + 0.07) * nearK)
		for hi in range(5):
			var s := -1.0 + 2.0 * (float(hi) + 0.5) / 5.0
			_seg(_rp(cx, cy, w * (s - 0.16), -h * 0.82, ca, sa, zr), _rp(cx, cy, w * (s + 0.16), h * 0.82, ca, sa, zr), hatch)
		return
	if o.get("kind") == "brick":
		# COULEUR UNIE + EFFET FRAGILITÉ : remplissage uni puis fines FISSURES sombres en étoile (motif
		# déterministe par brique → pas de scintillement) qui disent « cassable ». Contour sombre discret.
		_wq(p0, p1, p2, p3, Color(f.r, f.g, f.b, nearK))
		var se := absf(float(o["x"])) * 0.0131 + absf(float(o["y"])) * 0.0173 + float(o["z"]) * 0.0007
		_crack_star(cx, cy, zr, w, h, se, fade, ca, sa)
		_loop([p0, p1, p2, p3], Color(0, 0, 0, 0.3 * fade + 0.12))
	else:
		# BLOC SOLIDE : même couleur que les murs, séparé par valeur/contour et non par une autre teinte.
		_wq(p0, p1, p2, p3, Color(f.r, f.g, f.b, nearK))
		_loop([p0, p1, p2, p3], Color(0, 0, 0, 0.5 * fade + 0.25))   # arête NOIRE : sépare du mur
		var ins := 0.85
		var ec := Color(minf(col.r * 2.2, 3.0), minf(col.g * 2.2, 3.0), minf(col.b * 2.2, 3.0), 0.92 * fade + 0.3)
		_loop([_rp(cx, cy, -w * ins, -h * ins, ca, sa, zr), _rp(cx, cy, w * ins, -h * ins, ca, sa, zr), _rp(cx, cy, w * ins, h * ins, ca, sa, zr), _rp(cx, cy, -w * ins, h * ins, ca, sa, zr)], ec)   # arête NÉON vive
		if o.get("cassable"):
			_crack_star(cx, cy, zr, w, h, absf(float(o["x"])) * 0.0131 + absf(float(o["y"])) * 0.0173 + float(o["z"]) * 0.0007, fade, ca, sa)
	if o.get("boss") != null:
		_seg(p0, p2, Color(nn.r, nn.g, nn.b, 0.45)); _seg(p1, p3, Color(nn.r, nn.g, nn.b, 0.45))

func _powerup3d(pw: Dictionary, zr: float) -> void:
	var col := _powerup_color(pw.get("kind"))
	var fd := _fade(zr)   # FADE distance : loin = tamisé, proche = vif (cohérent avec parois/obstacles)
	col = Color(col.r * (0.4 + 0.6 * fd), col.g * (0.4 + 0.6 * fd), col.b * (0.4 + 0.6 * fd))
	var sx := 42.0; var sy := 42.0
	var t := game.time * 2.2
	var x: float = pw["x"]; var y: float = pw["y"]
	var top := _p3(x, y - sy, zr); var bot := _p3(x, y + sy, zr)
	var eq := []
	for i in range(4):
		var a := t + i * PI / 2.0
		eq.append(_p3(x + cos(a) * sx, y, zr - sin(a) * sx))
	# TRAITS ÉPAIS (David) : quads additifs brillants au lieu de lignes 1 px + halo doux derrière.
	var glow := Color(col.r, col.g, col.b, 0.5 * fd + 0.1)
	var th := 0.024
	for i in range(4):
		_seg_thick(eq[i], eq[(i + 1) % 4], col, th)
		_seg_thick(eq[i], top, col, th)
		_seg_thick(eq[i], bot, col, th)
		_seg_thick(eq[i], eq[(i + 1) % 4], glow, th * 2.1)
		_seg_thick(eq[i], top, glow, th * 2.1)
		_seg_thick(eq[i], bot, glow, th * 2.1)
	_powerup_rune(String(pw.get("kind", "")), x, y, zr - 10.0, fd)

func _powerup_rune(kind: String, x: float, y: float, zr: float, fade: float) -> void:
	var s := 22.0
	var ink := Color(2.8, 2.8, 2.8, 0.42 + 0.58 * fade)
	var p := func(dx: float, dy: float) -> Vector3:
		return _p3(x + dx, y + dy, zr)
	var line := func(ax: float, ay: float, bx: float, by: float) -> void:
		_seg_thick(p.call(ax, ay), p.call(bx, by), ink, 0.018)
	match kind:
		"life":
			line.call(-s, 0.0, s, 0.0); line.call(0.0, -s, 0.0, s)
		"bigger":
			_loop([p.call(-s, -s), p.call(s, -s), p.call(s, s), p.call(-s, s)], ink)
		"smaller":
			var q := s * 0.55
			_loop([p.call(-q, -q), p.call(q, -q), p.call(q, q), p.call(-q, q)], ink)
		"twin":
			line.call(-s * 0.45, -s, -s * 0.45, s); line.call(s * 0.45, -s, s * 0.45, s)
		"glue":
			line.call(-s, -s, s, s); line.call(s, -s, -s, s)
		"slow":
			line.call(-s, -s * 0.45, s, -s * 0.45); line.call(-s, s * 0.45, s, s * 0.45)
		"multi":
			line.call(-s, 0.0, s, 0.0); line.call(0.0, -s, 0.0, s)
			line.call(-s * 0.72, -s * 0.72, s * 0.72, s * 0.72); line.call(s * 0.72, -s * 0.72, -s * 0.72, s * 0.72)
		"pierce":
			line.call(0.0, s, 0.0, -s); line.call(0.0, -s, -s * 0.7, -s * 0.25); line.call(0.0, -s, s * 0.7, -s * 0.25)
		"shield":
			_loop([p.call(0.0, -s), p.call(s, -s * 0.2), p.call(0.0, s), p.call(-s, -s * 0.2)], ink)
		"x2":
			line.call(-s, -s, 0.0, s); line.call(0.0, -s, -s, s)
			line.call(s * 0.25, -s, s, -s); line.call(s, -s, s * 0.25, s); line.call(s * 0.25, s, s, s)
		"fast":
			line.call(-s, -s, 0.0, 0.0); line.call(0.0, 0.0, -s, s)
			line.call(0.0, -s, s, 0.0); line.call(s, 0.0, 0.0, s)
		"fog":
			line.call(-s, -s * 0.65, s * 0.45, -s * 0.65)
			line.call(-s * 0.45, 0.0, s, 0.0)
			line.call(-s, s * 0.65, s * 0.45, s * 0.65)
		_:
			line.call(-s, 0.0, s, 0.0)

## AIMANT = FER À CHEVAL danger cartoon EN VOLUME (rouge standard, orange assisté) : U extrudé
## sur son axe local Y (épaisseur `thick` réglable), taille `size`, position LIBRE (x,y,z) et rotation
## 3 axes — même base Level.rot_basis que le reste. Posé au sol sans rotation ; défauts dérivés de
## `side` pour les aimants muraux existants et procéduraux. Embouts BLANCS côté joueur, pulse doux.
func _magnet3d(m: Dictionary, zr: float) -> void:
	var HWl := float(C.HALF_W); var HHl := float(C.HALF_H)
	var side: int = int(m.get("side", 3))
	var defx := 0.0; var defy := 0.0; var defrz := 0.0
	match side:
		0: defx = -HWl; defrz = 90.0
		1: defx = HWl; defrz = -90.0
		2: defy = -HHl; defrz = 180.0
		3: defy = HHl
	var mx: float = float(m.get("x", defx))
	var my: float = float(m.get("y", defy))
	var B := Level.rot_basis(float(m.get("rx", 0.0)), float(m.get("ry", 0.0)), float(m.get("rz", defrz)))
	var sizeK: float = float(m.get("size", 1.0))
	var t2: float = float(m.get("thick", 44.0)) * 0.5
	var fd := _fade(zr)
	var nk := clampf((zr - 10.0) / 80.0, 0.0, 1.0)   # fondu near (cohérent obstacles)
	if nk <= 0.001:
		return
	var pulse := 1.0 + 0.05 * sin(game.time * 2.5)
	var R := 84.0 * sizeK * pulse       # rayon extérieur du U
	var rI := 46.0 * sizeK * pulse      # rayon intérieur (branche épaisse)
	var arm := 62.0 * sizeK * pulse     # branches vers le joueur
	var tip := 26.0 * sizeK * pulse     # embouts blancs
	var zc := 30.0 * sizeK              # centre de l'arc (côté fond)
	var P := func(lx: float, ly: float, lz: float) -> Vector3:
		var wp: Vector3 = B * Vector3(lx, ly, lz)
		return _p3(mx + wp.x, my + wp.y, zr + wp.z)
	var sh := 0.42 + 0.58 * fd
	var danger := Accessibility.danger_color(_colorMode)
	var RED := Color(danger.r * sh, danger.g * sh, danger.b * sh, nk)
	var REDb := Color(RED.r * 0.55, RED.g * 0.55, RED.b * 0.55, nk)
	var REDo := Color(RED.r * 0.82, RED.g * 0.82, RED.b * 0.82, nk)
	var REDi := Color(RED.r * 0.62, RED.g * 0.62, RED.b * 0.62, nk)
	var WHT := Color(0.93 * sh, 0.94 * sh, 1.00 * sh, nk)
	var WHTb := Color(WHT.r * 0.62, WHT.g * 0.62, WHT.b * 0.62, nk)
	var DARK := Color(0.02, 0.01, 0.01, (0.7 * fd + 0.2) * nk)
	# BOÎTE locale x0..x1 × z0..z1, épaisseur ±t2 en Y local : 6 faces (branches + embouts)
	var box := func(x0: float, x1: float, z0: float, z1: float, cf: Color, cb: Color, cw: Color) -> void:
		_wq(P.call(x0, -t2, z0), P.call(x1, -t2, z0), P.call(x1, -t2, z1), P.call(x0, -t2, z1), cf)
		_wq(P.call(x0, t2, z0), P.call(x1, t2, z0), P.call(x1, t2, z1), P.call(x0, t2, z1), cb)
		_wq(P.call(x0, -t2, z0), P.call(x1, -t2, z0), P.call(x1, t2, z0), P.call(x0, t2, z0), cw)
		_wq(P.call(x0, -t2, z1), P.call(x1, -t2, z1), P.call(x1, t2, z1), P.call(x0, t2, z1), cw)
		_wq(P.call(x0, -t2, z0), P.call(x0, -t2, z1), P.call(x0, t2, z1), P.call(x0, t2, z0), cw)
		_wq(P.call(x1, -t2, z0), P.call(x1, -t2, z1), P.call(x1, t2, z1), P.call(x1, t2, z0), cw)
	# ARC du U (8 segments) : anneaux dessus/dessous + parois extérieure/intérieure = vrai tore carré
	for i in range(8):
		var a0 := PI * float(i) / 8.0
		var a1 := PI * float(i + 1) / 8.0
		var ox0 := cos(a0) * R; var oz0 := zc + sin(a0) * R
		var ox1 := cos(a1) * R; var oz1 := zc + sin(a1) * R
		var ix0 := cos(a0) * rI; var iz0 := zc + sin(a0) * rI
		var ix1 := cos(a1) * rI; var iz1 := zc + sin(a1) * rI
		_wq(P.call(ox0, -t2, oz0), P.call(ox1, -t2, oz1), P.call(ix1, -t2, iz1), P.call(ix0, -t2, iz0), RED)
		_wq(P.call(ox0, t2, oz0), P.call(ox1, t2, oz1), P.call(ix1, t2, iz1), P.call(ix0, t2, iz0), REDb)
		_wq(P.call(ox0, -t2, oz0), P.call(ox1, -t2, oz1), P.call(ox1, t2, oz1), P.call(ox0, t2, oz0), REDo)
		_wq(P.call(ix0, -t2, iz0), P.call(ix1, -t2, iz1), P.call(ix1, t2, iz1), P.call(ix0, t2, iz0), REDi)
		_seg(_front_p(P.call(ox0, -t2, oz0)), _front_p(P.call(ox1, -t2, oz1)), DARK)
	# BRANCHES rouges + EMBOUTS blancs (boîtes extrudées) + contour cartoon
	for sgn: float in [-1.0, 1.0]:
		box.call(sgn * rI, sgn * R, zc - arm, zc, RED, REDb, REDo)
		box.call(sgn * rI, sgn * R, zc - arm - tip, zc - arm, WHT, WHTb, Color(WHT.r * 0.8, WHT.g * 0.8, WHT.b * 0.8, nk))
		_loop([_front_p(P.call(sgn * rI, -t2, zc)), _front_p(P.call(sgn * R, -t2, zc)), _front_p(P.call(sgn * R, -t2, zc - arm - tip)), _front_p(P.call(sgn * rI, -t2, zc - arm - tip))], DARK)
		# étincelle d'attraction qui pulse au bout de chaque embout
		var sx := sgn * (rI + R) * 0.5
		var spark := Color(1.6, 1.5, 2.2, (0.3 + 0.3 * sin(game.time * 6.0 + sgn)) * fd * nk)
		_seg_thick(P.call(sx, 0.0, zc - arm - tip - 8.0), P.call(sx, 0.0, zc - arm - tip - 24.0 - 10.0 * sizeK), spark, 0.02)

func _powerup_color(kind) -> Color:
	return Accessibility.powerup_color(kind, _colorMode)

## Options ACTIVES sur la raquette (une seule bordure les résume toutes par sa couleur/animation).
func _paddle_active_powers() -> Array:
	var a := []
	if game.pierceT > 0.0: a.append("pierce")
	if game.shieldOn: a.append("shield")
	if game.scoreMulT > 0.0: a.append("x2")
	if game.fastT > 0.0: a.append("fast")
	if game.fogT > 0.0: a.append("fog")
	if game.twinActive: a.append("twin")
	if game.glue: a.append("glue")
	return a

## Couleur du cadre raquette : UNE bordure. Sans option = teinte du thème (léger frisson). Avec options =
## couleur mélangée des options + DÉFILÉ arc-en-ciel dynamique + pulse (plus d'options = plus vif).
func _paddle_color() -> Color:
	var t: float = game.time
	var powers := _paddle_active_powers()
	if powers.size() > 0:
		var mix := Color(0, 0, 0)
		for k in powers:
			mix += _powerup_color(k)
		mix /= float(powers.size())
		var h: float = fmod(mix.h + t * 0.22, 1.0)   # arc-en-ciel DYNAMIQUE : la teinte défile
		var pulse: float = 0.80 + 0.20 * sin(t * 10.0)
		var c := Color.from_hsv(h, clampf(mix.s + 0.15, 0.45, 1.0), 1.0) * pulse
		return Color(minf(c.r, 1.0), minf(c.g, 1.0), minf(c.b, 1.0), 0.98)
	var pc := _theme()
	var coated := Cosmetics.paddle_color(profile, pc)
	var base := Color.from_hsv(fmod(coated.h + 0.02 * sin(t * 0.7), 1.0), coated.s, minf(coated.v * 1.18, 1.0))
	return Color(minf(base.r, 1.0), minf(base.g, 1.0), minf(base.b, 1.0), 0.96)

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

## LOOK de la bille : CHROME PUR partout — sa couleur vient des VRAIS reflets (sonde qui capture le
## décor LOCAL de la balle), plus JAMAIS d'émission plaquée (la « boule violette en décor jaune » =
## émission fixe du sol stars, indépendante de la teinte du niveau — supprimée, comme lava/ice/disco).
## Seul le disco garde son mesh à FACETTES : c'est de la géométrie, pas une teinte.
func _apply_ball_theme() -> void:
	var bz: float = game.balls[0].z if not game.balls.is_empty() else game.playerZ
	var fl := String(_decor_at(bz).get("floor", ""))
	var disco := fl == "disco"
	if disco:
		if _ball.mesh != _ballMeshDisco:
			_ball.mesh = _ballMeshDisco                              # FACETTES (boîte de nuit)
	else:
		var target_mesh := _ballMeshWeak if _renderQuality == RENDER_QUALITY_WEAK else _ballMeshNormal
		if _ball.mesh != target_mesh:
			_ball.mesh = target_mesh
	var appearance := Cosmetics.ball_appearance(profile, disco)
	_ballMat.albedo_color = appearance.get("albedo", Color(0.96, 0.97, 1.0))
	_ballMat.metallic = float(appearance.get("metallic", 1.0))
	_ballMat.roughness = float(appearance.get("roughness", 0.0))
	_ballMat.emission_enabled = false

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
	var x := clampf(game.paddle.x, -maxf(0.0, float(C.HALF_W) - hw), maxf(0.0, float(C.HALF_W) - hw))
	var y := clampf(game.paddle.y, -maxf(0.0, float(C.HALF_H) - hh), maxf(0.0, float(C.HALF_H) - hh))
	var t := 7.0   # trait FIN façon original (l'épais faisait moche sur écran étroit)
	var col := _paddle_color()
	if game.status == "ready":
		# ANTICIPATION du service : le cadre PULSE (cadence liée à la vitesse de lancement du stage).
		var cad: float = 5.0 + game._launch_speed() / C.MAX_VZ * 2.0
		col.a *= 0.3 + 0.7 * (0.5 + 0.5 * sin(game.time * cad))
	var im := _paddleGeometry
	im.clear_surfaces()
	im.surface_begin(Mesh.PRIMITIVE_TRIANGLES)
	# UNE SEULE bordure (4 barres) — sa couleur/animation (arc-en-ciel selon options) suffit, PAS d'éclairs.
	_pq(im, x - hw, y - hh, x + hw, y - hh + t, col)   # barre haut
	_pq(im, x - hw, y + hh - t, x + hw, y + hh, col)   # barre bas
	_pq(im, x - hw, y - hh, x - hw + t, y + hh, col)   # barre gauche
	_pq(im, x + hw - t, y - hh, x + hw, y + hh, col)   # barre droite
	im.surface_end()
	# VITRE : simple pane intérieure avec NORMALE face caméra → c'est le MATÉRIAU verre (réfraction écran +
	# spéculaire + fresnel de bord, cf _build_dynamic) qui fait le rendu réaliste, PAS un reflet dessiné.
	var gi := _paddleGlassGeometry
	gi.clear_surfaces()
	gi.surface_begin(Mesh.PRIMITIVE_TRIANGLES)
	_pqn(gi, x - hw + t, y - hh + t, x + hw - t, y + hh - t)
	gi.surface_end()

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

## Quad de VITRE au plan joueur, avec NORMALE face caméra (0,0,1) → le matériau verre (réfraction/
## spéculaire/fresnel) s'éclaire correctement. Couleur laissée au matériau (pas de vertex color).
func _pqn(im: ImmediateMesh, x0: float, y0: float, x1: float, y1: float) -> void:
	var n := Vector3(0.0, 0.0, 1.0)
	var a := _p3(x0, y0, 0.0); var b := _p3(x1, y0, 0.0); var c := _p3(x1, y1, 0.0); var d := _p3(x0, y1, 0.0)
	for v in [a, b, c, a, c, d]:
		im.surface_set_normal(n); im.surface_add_vertex(v)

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
		# RE-CAPTURE THROTTLÉE (60 fps) : re-render de la sonde 1 frame sur 5 au lieu de chaque frame.
		# + IMMÉDIATE quand la balle change de stage : le reflet montre le BON décor dès la frame
		# suivante (sinon ~83 ms de couleurs de l'ancien niveau sur le chrome).
		_probeTick += 1
		var pstage: int = game.stage_index_at(b.z) if game.has_method("stage_index_at") else 0
		var probe_step := 14 if _renderQuality == RENDER_QUALITY_WEAK else 5
		if _probeTick % probe_step == 0 or pstage != _probeStage:
			_refProbe.update_mode = ReflectionProbe.UPDATE_ONCE
			_probeStage = pstage
	if not b.stuck:                                # trail : positions absolues récentes
		_trail.append(Vector3(bx, by, b.z))
		if _trail.size() > 14:
			_trail.remove_at(0)
	else:
		_trail.clear()

# --------------------------------------------------------------- INPUT
## Réaction visuelle à un event du cœur : particules + shake + squash raquette.
func _react_event(ev: Dictionary) -> void:
	var et := String(ev.get("type", ""))
	var ez: float = game.playerZ + float(ev.get("depth", 0.0))
	var ex: float = float(ev.get("x", 0.0))
	var ey: float = float(ev.get("y", 0.0))
	if et in ["break", "perfect", "cleared"] and game.time - _lastShockT > 0.14:   # ANNEAU DE CHOC : GROS impacts seulement
		_lastShockT = game.time
		var scol := Color(2.4, 1.3, 0.5) if et == "break" else (Color(2.4, 2.0, 0.9) if et == "perfect" else Color(2.0, 2.4, 3.0))
		var sthick := 0.032 if et == "break" and _cassable_gate_at(float(ev.get("depth", 0.0))) else 0.020   # casse cassable = ring épais
		_shocks.append({"x": ex, "y": ey, "z": ez, "t0": game.time, "col": scol, "thick": sthick})
		if _shocks.size() > 2:
			_shocks.pop_front()
	match et:
		"launch", "powerup", "levelup", "cleared", "stage_recovery", "chapter_recovery":
			_haptic("medium")
		"lose", "break", "gameover", "win":
			_haptic("heavy")
		"paddle", "perfect", "wallX", "wallY", "gate", "obstacle", "electric":
			_haptic("light")
	match et:
		"paddle", "perfect":
			_padHitT = game.time
			if et == "perfect":
				_spawn_burst(ex, ey, game.playerZ + 30.0, Color(1.0, 0.9, 0.4), 14)   # clutch save = plus dense
				_shakeT = maxf(_shakeT, 0.30)
				_flashT = maxf(_flashT, 0.20)
		"cleared":
			# FRANCHISSEMENT de mur : gratifiant — éclat scalé au COMBO (points = POINTS_VOLLEY*combo, render-only).
			var cmb := int(float(ev.get("points", 0)) / float(C.POINTS_VOLLEY))
			_spawn_burst(ex, ey, ez, Color(1.0, 1.0, 1.0), clampi(10 + cmb * 2, 10, 18))
			_shakeT = maxf(_shakeT, 0.18)
		"lose":
			# PERTE DE VIE : feedback FRANC — flash rouge + secousse forte + WOBBLE de la raquette (mi-courbe).
			if _editor != null and _editor.test_mode:
				_editor.test_loses += 1   # verdict du test éditeur
				if not game.balls.is_empty():
					var _lb = game.balls[0]
					_editor.ghost_losses.append(Vector3(_lb.x, _lb.y, _lb.z))   # croix rouge sur le fantôme
			_spawn_burst(game.paddle.x, game.paddle.y, game.playerZ, Accessibility.danger_color(_colorMode), 16)
			_shakeT = maxf(_shakeT, 0.55)
			_padHitT = game.time - 0.12   # squash/stretch entamé à mi-course = tremblement distinct d'un catch
			_loseFlashT = 0.30   # flash DANGER dédié (distinct du flash blanc d'impact)
		"wallX", "wallY":
			var wc := _theme()
			_spawn_burst(ex, ey, ez, Color(wc.r, wc.g, wc.b), 4)
		"gate":
			var gc := _theme()
			_spawn_burst(ex, ey, ez, Color(gc.r, gc.g, gc.b), 6)
			# MUR CASSABLE entamé (PV restants) : étincelles orange au point d'impact — on sent le mur s'abîmer.
			if _cassable_gate_at(float(ev.get("depth", 0.0))):
				_spawn_burst(ex, ey, ez, Color(1.0, 0.4, 0.2), 5)
		"break":
			var bc := _theme()
			_spawn_burst(ex, ey, ez, Color(bc.r, bc.g, bc.b), 18)
			_spawn_burst(ex, ey, ez, Color(1.0, 0.56, 0.16), 10)
			if _cassable_gate_at(float(ev.get("depth", 0.0))):   # casse FINALE d'un mur cassable = débris en plus
				_spawn_burst(ex, ey, ez, Color(0.8, 0.6, 0.4), 6)
			_shakeT = maxf(_shakeT, 0.40)
			_flashT = maxf(_flashT, 0.18)
		"powerup":
			_spawn_burst(ex, ey, ez, Color(0.5, 1.0, 0.6), 8)
		"obstacle":
			var oc := _theme()
			_spawn_burst(ex, ey, ez, Color(oc.r, oc.g, oc.b), 5)
	if _reducedFx:
		_shakeT = minf(_shakeT, 0.08)
		_flashT = minf(_flashT, 0.04)
		_loseFlashT = minf(_loseFlashT, 0.10)
		if _shocks.size() > 1:
			_shocks = _shocks.slice(_shocks.size() - 1)

## Y a-t-il un mur CASSABLE à cette profondeur relative ? (détection render-side, aucun champ d'événement core)
func _cassable_gate_at(depth: float) -> bool:
	for g in game.gates:
		if g.get("cassable") and absf((float(g["z"]) - game.playerZ) - depth) < 1.0:
			return true
	return false

func _spawn_burst(x: float, y: float, z: float, col: Color, n: int) -> void:
	if _reducedFx:
		n = mini(n, 4)
	for _i in range(n):
		var ang := randf() * TAU
		var sp := 90.0 + randf() * 230.0
		var vz := (randf() - 0.5) * 340.0
		_particles.append({"p": Vector3(x, y, z), "v": Vector3(cos(ang) * sp, sin(ang) * sp, vz), "life": 0.26 + randf() * 0.20, "col": col})
	var cap := 24 if _reducedFx else (42 if _renderQuality == RENDER_QUALITY_WEAK else 180)
	if _particles.size() > cap:
		_particles = _particles.slice(_particles.size() - cap)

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

func _is_real_touch_event(event: InputEvent) -> bool:
	var os_name := OS.get_name()
	if os_name == "iOS" or os_name == "Android" or os_name == "Web":
		return true
	# macOS trackpads can emit mouse-emulated ScreenTouch events. If accepted here,
	# desktop controls stay stuck in "one finger" mode and wheel/pinch gestures are ignored.
	return os_name != "macOS" and event.device != -1

func _remember_touch(pos: Vector2) -> void:
	_lastTouchMs = Time.get_ticks_msec()
	_lastTouchPos = pos

func _is_synthetic_mouse_after_touch(event: InputEvent) -> bool:
	if not (event is InputEventMouseButton):
		return false
	if not (OS.has_feature("web") or OS.get_name() in ["iOS", "Android"]):
		return false
	var age := Time.get_ticks_msec() - _lastTouchMs
	if age < 0 or age > 700:
		return false
	if not _lastTouchPos.is_finite():
		return true
	return event.position.distance_to(_lastTouchPos) < 96.0

func _trackpad_pulse(strength: float, boost := false, seconds := TRACKPAD_PULSE_S) -> void:
	_trackpadAdvanceT = maxf(_trackpadAdvanceT, seconds)
	_trackpadHeat = clampf(_trackpadHeat + strength, 0.0, 1.0)
	if boost or _trackpadHeat > 0.70:
		_trackpadBoostT = maxf(_trackpadBoostT, seconds * 1.35)
	_titleSinceMs = Time.get_ticks_msec()

func _haptic(kind: String) -> void:
	if not _hapticsEnabled:
		return
	var os_name := OS.get_name()
	if os_name != "iOS" and os_name != "Android":
		return
	var now := Time.get_ticks_msec()
	var gap := 45
	var duration := 22
	match kind:
		"heavy":
			gap = 120
			duration = 88
		"medium":
			gap = 80
			duration = 46
		"light":
			gap = 40
			duration = 18
	if now - _lastHapticMs < gap:
		return
	_lastHapticMs = now
	Input.vibrate_handheld(duration)

## MULTITOUCH iPhone (porté de la version 2D) : tap court = lancer, drag relatif = raquette (gèle au lâcher).
func _input(event: InputEvent) -> void:
	if event is InputEventKey and event.pressed and not event.echo and event.keycode == KEY_F8 and _adminPanel != null:
		_adminPanel.toggle()
		get_viewport().set_input_as_handled()
		return
	# Le panneau est un Control plein écran : laisser ses champs/boutons recevoir
	# l'événement, sans déclencher les hitboxes du HUD placées derrière.
	if _adminPanel != null and _adminPanel.visible:
		return
	# EN ÉDITION : on ne consomme rien ici → les Controls du HUD (GUI) reçoivent leurs taps, et les taps
	# sur la vue 3D (hors HUD) retombent dans _unhandled_input pour le placement/sélection.
	if _editor != null and _editor.active:
		return
	if _handle_hud_button_input(event):
		return
	if _is_synthetic_mouse_after_touch(event):
		get_viewport().set_input_as_handled()
		return
	if event is InputEventScreenTouch and _is_real_touch_event(event):
		if event.pressed:
			_remember_touch(event.position)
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
					var release_ms := Time.get_ticks_msec()
					if _touchControls == MobileControls.MODE_SIMPLE and game != null and String(game.status) == "playing" \
						and MobileControls.is_double_tap(release_ms, _lastTapReleaseMs):
						_touchBoostT = maxf(_touchBoostT, MobileControls.BOOST_SECONDS)
						_haptic("light")
					else:
						_pendingTap = true   # contact court + peu bougé = TAP = lancer/rejouer
					_lastTapReleaseMs = release_ms
				_firstTouch = -1
	elif event is InputEventScreenDrag and _is_real_touch_event(event):
		if _touches.has(event.index):
			_touches[event.index] = event.position
		if event.index == _firstTouch:
			_tapMoved += event.relative.length()
	# SOURIS DESKTOP : device == -1 = souris ÉMULÉE iOS (déjà couverte par le tactile réel) → exclue.
	elif event is InputEventMouseMotion and event.device != -1:
		_mousePos = event.position
		_mouseMs = Time.get_ticks_msec()
		_titleSinceMs = Time.get_ticks_msec()   # bouger la souris repousse l'attract, comme le tactile
		if _lmbDown:
			_lmbMoved += event.relative.length()
	elif event is InputEventPanGesture:
		_trackpad_pulse(minf(0.65, event.delta.length() * 0.08 + 0.10), false)
	elif event is InputEventMagnifyGesture:
		_trackpad_pulse(0.70, true, TRACKPAD_PULSE_S * 1.2)
	elif event is InputEventMouseButton and event.device != -1 and event.button_index == MOUSE_BUTTON_MIDDLE and event.pressed:
		_toggle_layout_mode()
		get_viewport().set_input_as_handled()
	# Trackpad Mac: un scroll deux doigts arrive souvent comme molette haute résolution plutôt que PanGesture.
	elif event is InputEventMouseButton and event.device != -1 \
		and event.button_index in [MOUSE_BUTTON_WHEEL_UP, MOUSE_BUTTON_WHEEL_DOWN, MOUSE_BUTTON_WHEEL_LEFT, MOUSE_BUTTON_WHEEL_RIGHT]:
		var wheel_strength := 0.24
		if absf(event.factor) > 0.01:
			wheel_strength = minf(0.65, absf(event.factor) * 0.22 + 0.08)
		_trackpad_pulse(wheel_strength, false)
	elif event is InputEventMouseButton and event.device != -1 and event.button_index == MOUSE_BUTTON_RIGHT and event.pressed:
		# Secondary click/tap on a MacBook trackpad is the closest reliable "multi-finger" click event Godot exposes.
		_trackpad_pulse(0.70, true, TRACKPAD_PULSE_S * 1.2)
	elif event is InputEventMouseButton and event.device != -1 and event.button_index == MOUSE_BUTTON_LEFT:
		if event.pressed:
			_lmbDown = true
			_lmbMs = Time.get_ticks_msec()
			_lmbMoved = 0.0
			_titleSinceMs = Time.get_ticks_msec()
		else:
			if _lmbDown and Time.get_ticks_msec() - _lmbMs < 250 and _lmbMoved < 20.0:
				_pendingTap = true   # clic court + peu bougé = TAP = lancer
			_lmbDown = false

## Placement/sélection dans la vue 3D : ne reçoit que les taps NON consommés par le HUD (Controls STOP).
func _unhandled_input(event: InputEvent) -> void:
	if _editor != null and _editor.active and _editor3d != null:
		if _editor3d.handle_touch(event):
			get_viewport().set_input_as_handled()

func _handle_hud_button_input(event: InputEvent) -> bool:
	if _editor != null and _editor.active:
		return false
	var pos := Vector2.INF
	if event is InputEventScreenTouch and event.pressed and _is_real_touch_event(event):
		_remember_touch(event.position)
		pos = event.position
	elif event is InputEventMouseButton and event.button_index == MOUSE_BUTTON_LEFT and event.pressed:
		if _is_synthetic_mouse_after_touch(event):
			get_viewport().set_input_as_handled()
			return true
		pos = event.position
	else:
		return false
	var sz := get_viewport().get_visible_rect().size
	if game != null and String(game.status) in ["title", "intro"]:
		_titleSinceMs = Time.get_ticks_msec()
	if _paywallOpen:
		if _hud_button_rect("pay_buy", sz).has_point(pos):
			_buy_paywall_product()
		elif _hud_button_rect("pay_restore", sz).has_point(pos):
			_restore_store_purchases()
		elif _hud_button_rect("pay_close", sz).has_point(pos):
			_close_paywall()
		else:
			_request_hud_refresh()
		get_viewport().set_input_as_handled()
		return true
	if _tutorialMode and (_tutorialComplete or _tutorialFailed):
		if _hud_button_rect("tutorial_primary", sz).has_point(pos):
			if _tutorialComplete:
				_start_campaign_mode("generated")
			else:
				_start_tutorial_run()
		elif _hud_button_rect("tutorial_secondary", sz).has_point(pos):
			if _tutorialComplete:
				_start_tutorial_run()
			else:
				_exit_tutorial_to_title()
		get_viewport().set_input_as_handled()
		return true
	if _touchMode and String(game.status) in ["playing", "paused"]:
		if _hud_button_rect("pause", sz).has_point(pos):
			inp.pauseToggle = true
			get_viewport().set_input_as_handled()
			return true
		if String(game.status) == "playing" and _touchControls == MobileControls.MODE_SIMPLE \
			and _hud_button_rect("boost", sz).has_point(pos):
			_touchBoostT = maxf(_touchBoostT, MobileControls.BOOST_SECONDS)
			_haptic("light")
			_request_hud_refresh()
			get_viewport().set_input_as_handled()
			return true
	if String(game.status) in ["title", "intro"]:
		if _tutorialOpen:
			if _hud_button_rect("tutorial_try", sz).has_point(pos):
				_start_tutorial_run()
			elif _hud_button_rect("tutorial_close", sz).has_point(pos):
				_tutorialOpen = false
			_request_hud_refresh()
			get_viewport().set_input_as_handled()
			return true
		if _chapterMapOpen:
			if _hud_button_rect("map_close", sz).has_point(pos):
				_chapterMapOpen = false
				_request_hud_refresh()
				get_viewport().set_input_as_handled()
				return true
			var map_model := CampaignMap.build(profile, _campaignMode, _campaign_stage_count(_campaignMode))
			var chapters: Array = map_model.get("chapters", [])
			if _hud_button_rect("map_play", sz).has_point(pos):
				_play_selected_chapter()
				get_viewport().set_input_as_handled()
				return true
			for raw in chapters:
				if raw is Dictionary:
					var chapter_data := raw as Dictionary
					var chapter_number := int(chapter_data.get("chapter", 0))
					if _hud.chapter_map_card_rect(chapter_number, sz).has_point(pos):
						_chapterSelected = chapter_number
						_request_hud_refresh()
						get_viewport().set_input_as_handled()
						return true
			get_viewport().set_input_as_handled()
			return true
		if _optionsOpen:
			if _hud_button_rect("options", sz).has_point(pos):
				_optionsOpen = false
				_dataOptionsOpen = false
				_cosmeticsOpen = false
				_request_hud_refresh()
				get_viewport().set_input_as_handled()
				return true
			if _cosmeticsOpen:
				if _hud_button_rect("cosmetics_back", sz).has_point(pos):
					_cosmeticsOpen = false
					_cosmeticsStatus = ""
				else:
					var cosmetic_selected := false
					for kind in Cosmetics.KINDS:
						for index in range(Cosmetics.catalog(kind).size()):
							if _hud.cosmetic_card_rect(kind, index, sz).has_point(pos):
								select_cosmetic(kind, index)
								cosmetic_selected = true
								break
						if cosmetic_selected:
							break
					if not cosmetic_selected and not _hud_button_rect("cosmetics_panel", sz).has_point(pos):
						_cosmeticsOpen = false
						_cosmeticsStatus = ""
				_request_hud_refresh()
				get_viewport().set_input_as_handled()
				return true
			if _dataOptionsOpen:
				if _hud_button_rect("data_back", sz).has_point(pos):
					_dataOptionsOpen = false
					_localTelemetryStatus = ""
				elif _hud_button_rect("data_toggle", sz).has_point(pos):
					if _localTelemetry.set_enabled(not _localTelemetry.is_enabled()):
						_localTelemetry.save()
					_localTelemetryStatus = ""
				elif _hud_button_rect("data_copy", sz).has_point(pos):
					DisplayServer.clipboard_set(_localTelemetry.export_json())
					_localTelemetryStatus = "copied"
					_localTelemetryStatusT = 3.0
				elif _hud_button_rect("data_clear", sz).has_point(pos):
					if _localTelemetryStatus == "confirm_clear":
						_localTelemetry.clear()
						_localTelemetryStatus = "cleared"
						_localTelemetryStatusT = 3.0
					else:
						_localTelemetryStatus = "confirm_clear"
						_localTelemetryStatusT = 8.0
				elif not _hud_button_rect("data_panel", sz).has_point(pos):
					_dataOptionsOpen = false
					_localTelemetryStatus = ""
				_request_hud_refresh()
				get_viewport().set_input_as_handled()
				return true
			if _hud_button_rect("options_close", sz).has_point(pos):
				_optionsOpen = false
				_dataOptionsOpen = false
				_cosmeticsOpen = false
				_request_hud_refresh()
				get_viewport().set_input_as_handled()
				return true
			for q in ["quality_weak", "quality_strong"]:
				if _hud_button_rect(q, sz).has_point(pos):
					_set_render_quality(RENDER_QUALITY_WEAK if q == "quality_weak" else RENDER_QUALITY_STRONG)
					_request_hud_refresh()
					get_viewport().set_input_as_handled()
					return true
			for control in ["controls_simple", "controls_classic"]:
				if _hud_button_rect(control, sz).has_point(pos):
					_set_touch_controls(MobileControls.MODE_SIMPLE if control == "controls_simple" else MobileControls.MODE_CLASSIC)
					get_viewport().set_input_as_handled()
					return true
			for fx in ["fx_comfort", "fx_neon"]:
				if _hud_button_rect(fx, sz).has_point(pos):
					_set_reduced_fx(fx == "fx_comfort")
					get_viewport().set_input_as_handled()
					return true
			for color_choice in ["color_standard", "color_assist"]:
				if _hud_button_rect(color_choice, sz).has_point(pos):
					_set_color_mode(Accessibility.COLOR_ASSIST if color_choice == "color_assist" else Accessibility.COLOR_STANDARD)
					get_viewport().set_input_as_handled()
					return true
			for hud_choice in ["hud_normal", "hud_large"]:
				if _hud_button_rect(hud_choice, sz).has_point(pos):
					_set_hud_size(Accessibility.HUD_LARGE if hud_choice == "hud_large" else Accessibility.HUD_NORMAL)
					get_viewport().set_input_as_handled()
					return true
			if _hud_button_rect("sound_toggle", sz).has_point(pos):
				_set_sound_enabled(bool(profile.get("muted", false)))
				get_viewport().set_input_as_handled()
				return true
			if _hud_button_rect("haptics_toggle", sz).has_point(pos):
				_set_haptics_enabled(not _hapticsEnabled)
				get_viewport().set_input_as_handled()
				return true
			for opt in ["easy", "normal", "hard"]:
				if _hud_button_rect(opt, sz).has_point(pos):
					game.difficulty = {"easy": 0, "normal": 1, "hard": 2}[opt]
					profile["difficulty"] = game.difficulty
					if not _adminActive:
						Storage.save_profile(profile)
					_request_hud_refresh()
					get_viewport().set_input_as_handled()
					return true
			if _hud_button_rect("restore", sz).has_point(pos):
				_restore_store_purchases()
				_request_hud_refresh()
				get_viewport().set_input_as_handled()
				return true
			if _hud_button_rect("cosmetics_options", sz).has_point(pos):
				_cosmeticsOpen = true
				_dataOptionsOpen = false
				_cosmeticsStatus = ""
				_request_hud_refresh()
				get_viewport().set_input_as_handled()
				return true
			if _hud_button_rect("data_options", sz).has_point(pos):
				_dataOptionsOpen = true
				_cosmeticsOpen = false
				_localTelemetryStatus = ""
				_request_hud_refresh()
				get_viewport().set_input_as_handled()
				return true
			if _adminPanel != null and _hud_button_rect("admin_options", sz).has_point(pos):
				_optionsOpen = false
				_dataOptionsOpen = false
				_cosmeticsOpen = false
				_adminPanel.open()
				_request_hud_refresh()
				get_viewport().set_input_as_handled()
				return true
			if not _hud_button_rect("options_panel", sz).has_point(pos):
				_optionsOpen = false
				_dataOptionsOpen = false
				_cosmeticsOpen = false
				_request_hud_refresh()
				get_viewport().set_input_as_handled()
				return true
			get_viewport().set_input_as_handled()
			return true
		if _layout_switch_visible() and _hud_button_rect("layout", sz).has_point(pos):
			_toggle_layout_mode()
			_titleSinceMs = Time.get_ticks_msec()
			get_viewport().set_input_as_handled()
			return true
		if _hud_button_rect("tutorial", sz).has_point(pos):
			_tutorialOpen = true
			_optionsOpen = false
			_paywallOpen = false
			_titleSinceMs = Time.get_ticks_msec()
			_request_hud_refresh()
			get_viewport().set_input_as_handled()
			return true
		if _hud_button_rect("map", sz).has_point(pos):
			_open_chapter_map()
			get_viewport().set_input_as_handled()
			return true
		if _hud_button_rect("daily", sz).has_point(pos):
			_refresh_daily_if_needed(true)
			_progressionNotice = ""
			_set_campaign_mode("daily")
			get_viewport().set_input_as_handled()
			return true
		if _hud_button_rect("play", sz).has_point(pos):
			if not (_title_can_resume_checkpoint() and _resume_checkpoint_run()):
				_start_title_selection()
			get_viewport().set_input_as_handled()
			return true
		if _title_can_resume_checkpoint() and _hud_button_rect("new", sz).has_point(pos):
			_start_title_selection()
			get_viewport().set_input_as_handled()
			return true
		if _hud_button_rect("episode1", sz).has_point(pos):
			_select_title_mode("episode1")
			_request_hud_refresh()
			get_viewport().set_input_as_handled()
			return true
		if _hud_button_rect("episode2", sz).has_point(pos):
			_select_title_mode("episode2")
			_request_hud_refresh()
			get_viewport().set_input_as_handled()
			return true
		if _hud_button_rect("episode3", sz).has_point(pos):
			_select_title_mode("episode3")
			_request_hud_refresh()
			get_viewport().set_input_as_handled()
			return true
		if _hud_button_rect("infinite", sz).has_point(pos):
			_select_title_mode("infinite")
			_request_hud_refresh()
			get_viewport().set_input_as_handled()
			return true
		if _hud_button_rect("options", sz).has_point(pos):
			_optionsOpen = not _optionsOpen
			_dataOptionsOpen = false
			_cosmeticsOpen = false
			_cosmeticsStatus = ""
			_localTelemetryStatus = ""
			_request_hud_refresh()
			get_viewport().set_input_as_handled()
			return true
	if String(game.status) in ["ready", "playing", "paused"] \
		and _layout_switch_visible() and _hud_button_rect("layout", sz).has_point(pos):
		_toggle_layout_mode()
		get_viewport().set_input_as_handled()
		return true
	if _hud_button_rect("editor", sz).has_point(pos):
		if commerce != null and not commerce.has_level_editor():
			_open_paywall(RicocheyCommerce.ENTITLEMENT_LEVEL_EDITOR)
			get_viewport().set_input_as_handled()
			return true
		if _editor != null:
			if _editor.test_mode and not _editor.active:
				_editor.resume_from_test(false)   # retour manuel pendant un test → contexte restauré
			else:
				if not _editor.active:
					_sync_editor_slot(_campaignMode if _campaignMode in ["official", "personal"] else "personal")
				_editor.toggle()
		_request_hud_refresh()
		get_viewport().set_input_as_handled()
		return true
	if String(game.status) in ["ready", "playing", "paused"] and _hud_button_rect("quit", sz).has_point(pos):
		_editorQuitRequested = true
		get_viewport().set_input_as_handled()
		return true
	return false

func _hud_button_rect(which: String, sz: Vector2) -> Rect2:
	if _hud != null:
		match which:
			"layout":
				if String(game.status) in ["title", "intro"]:
					return _hud.title_layout_button_rect(sz)
				if String(game.status) in ["ready", "playing", "paused"]:
					return _hud.game_layout_button_rect(sz)
			"episode1", "episode2", "episode3", "infinite":
				return _title_touch_hit_rect(which, _hud.title_mode_button_rect(which, sz), sz)
			"daily":
				return _title_touch_hit_rect(which, _hud.title_daily_button_rect(sz), sz)
			"play":
				return _title_touch_hit_rect(which, _hud.title_play_button_rect(sz), sz)
			"new":
				return _title_touch_hit_rect(which, _hud.title_new_button_rect(sz), sz)
			"tutorial":
				return _title_touch_hit_rect(which, _hud.title_tutorial_button_rect(sz), sz)
			"map":
				return _title_touch_hit_rect(which, _hud.title_map_button_rect(sz), sz)
			"map_close":
				return _hud.chapter_map_close_rect(sz)
			"map_play":
				return _hud.chapter_map_play_rect(sz)
			"tutorial_try":
				return _hud.tutorial_try_button_rect(sz)
			"tutorial_close":
				return _hud.tutorial_close_button_rect(sz)
			"tutorial_primary":
				return _hud.tutorial_primary_button_rect(sz)
			"tutorial_secondary":
				return _hud.tutorial_secondary_button_rect(sz)
			"pay_buy":
				return _hud.paywall_buy_rect(sz)
			"pay_restore":
				return _hud.paywall_restore_rect(sz)
			"pay_close":
				return _hud.paywall_close_rect(sz)
			"restore":
				return _hud.restore_button_rect(sz)
			"cosmetics_options":
				return _hud.cosmetics_options_button_rect(sz)
			"cosmetics_panel":
				return _hud.cosmetics_panel_rect(sz)
			"cosmetics_back":
				return _hud.cosmetics_back_rect(sz)
			"data_options":
				return _hud.data_options_button_rect(sz)
			"admin_options":
				return _hud.admin_options_button_rect(sz)
			"options_close":
				return _hud.options_close_button_rect(sz)
			"options_panel":
				return _hud.options_panel_rect(sz)
			"data_panel":
				return _hud.data_options_panel_rect(sz)
			"data_toggle":
				return _hud.data_toggle_rect(sz)
			"data_copy":
				return _hud.data_copy_rect(sz)
			"data_clear":
				return _hud.data_clear_rect(sz)
			"data_back":
				return _hud.data_back_rect(sz)
			"quality_weak":
				return _hud.quality_choice_rect("weak", sz)
			"quality_strong":
				return _hud.quality_choice_rect("strong", sz)
			"controls_simple":
				return _hud.controls_choice_rect("simple", sz)
			"controls_classic":
				return _hud.controls_choice_rect("classic", sz)
			"fx_comfort":
				return _hud.effects_choice_rect("comfort", sz)
			"fx_neon":
				return _hud.effects_choice_rect("neon", sz)
			"color_standard", "color_assist", "hud_normal", "hud_large":
				return _hud.accessibility_choice_rect(which, sz)
			"sound_toggle", "haptics_toggle":
				return _hud.feedback_choice_rect(which, sz)
			"pause":
				return _hud.pause_button_rect(sz)
			"boost":
				return _hud.boost_button_rect(sz)
			"quit":
				return _hud.quit_button_rect(sz)
			"easy", "normal", "hard":
				return _hud.option_choice_rect(which, sz)
			"options":
				if String(game.status) in ["title", "intro"]:
					return _title_touch_hit_rect(which, _hud.title_options_button_rect(sz), sz)
			"editor":
				if String(game.status) in ["title", "intro"]:
					return _title_touch_hit_rect(which, _hud.title_editor_button_rect(sz), sz)
				return _hud.editor_button_rect(sz)
	var safe := DisplayServer.get_display_safe_area()
	var safe_bottom := minf(sz.y, float(safe.position.y + safe.size.y))
	if safe.size.y <= 0 or safe_bottom <= 0.0:
		safe_bottom = sz.y
	var safe_top := maxf(14.0, float(safe.position.y) + 12.0)
	if which in ["episode1", "episode2", "episode3", "infinite"]:
		if sz.x >= 720.0 and sz.y >= 430.0:
			var gap := clampf(sz.x * 0.018, 16.0, 24.0)
			var h := clampf(sz.y * 0.088, 64.0, 78.0)
			var margin := clampf(sz.x * 0.070, 46.0, 110.0)
			var w := minf(540.0, (sz.x - margin * 2.0 - gap) * 0.5)
			var total_w := w * 2.0 + gap
			var x0 := (sz.x - total_w) * 0.5
			var y0 := safe_bottom - (h * 2.0 + gap + 30.0)
			var idx: int = int({"episode1": 0, "episode2": 1, "episode3": 2, "infinite": 3}[which])
			return Rect2(Vector2(x0 + float(idx % 2) * (w + gap), y0 + float(idx / 2) * (h + gap)), Vector2(w, h))
		var gap3 := 8.0
		var h3 := 46.0
		var w3 := minf(380.0, sz.x - 44.0)
		var x3 := maxf(16.0, (sz.x - w3) * 0.5)
		var idx3: int = int({"episode1": 0, "episode2": 1, "episode3": 2, "infinite": 3}[which])
		return Rect2(Vector2(x3, safe_bottom - 270.0 + float(idx3) * (h3 + gap3)), Vector2(w3, h3))
	if which in ["easy", "normal", "hard"]:
		var gap2 := 8.0
		var w2 := minf(118.0, (sz.x - 56.0) / 3.0)
		var x2 := maxf(16.0, (sz.x - (w2 * 3.0 + gap2 * 2.0)) * 0.5)
		var idx2: int = int({"easy": 0, "normal": 1, "hard": 2}[which])
		return Rect2(Vector2(x2 + float(idx2) * (w2 + gap2), safe_bottom - 357.0), Vector2(w2, 42.0))
	if which == "restore":
		var wr := minf(260.0, sz.x - 56.0)
		return Rect2(Vector2(maxf(16.0, (sz.x - wr) * 0.5), safe_bottom - 407.0), Vector2(wr, 42.0))
	if which == "pay_buy":
		var wb := minf(420.0, sz.x - 72.0)
		return Rect2(Vector2(maxf(24.0, (sz.x - wb) * 0.5), sz.y * 0.62), Vector2(wb, 50.0))
	if which == "pay_restore":
		var wp := minf(200.0, (sz.x - 88.0) * 0.5)
		var xp := maxf(24.0, (sz.x - (wp * 2.0 + 16.0)) * 0.5)
		return Rect2(Vector2(xp, sz.y * 0.72), Vector2(wp, 46.0))
	if which == "pay_close":
		var wc := minf(200.0, (sz.x - 88.0) * 0.5)
		var xc := maxf(24.0, (sz.x - (wc * 2.0 + 16.0)) * 0.5)
		return Rect2(Vector2(xc + wc + 16.0, sz.y * 0.72), Vector2(wc, 46.0))
	var y := safe_bottom - 68.0
	if which == "quit":
		return Rect2(Vector2(maxf(170.0, sz.x - 132.0), y), Vector2(116.0, 52.0))
	if which == "options":
		if String(game.status) in ["title", "intro"]:
			return Rect2(Vector2(maxf(176.0, sz.x - 162.0), safe_top), Vector2(144.0, 46.0))
		return Rect2(Vector2(maxf(170.0, sz.x - 154.0), y), Vector2(138.0, 52.0))
	if which == "editor" and String(game.status) in ["title", "intro"]:
		return Rect2(Vector2(18.0, safe_top), Vector2(144.0, 46.0))
	return Rect2(Vector2(16.0, y), Vector2(138.0, 52.0))

func _title_touch_hit_rect(which: String, r: Rect2, sz: Vector2) -> Rect2:
	if not (OS.has_feature("web") or OS.get_name() in ["iOS", "Android"]):
		return r
	if not (String(game.status) in ["title", "intro"]):
		return r
	var g := clampf(minf(sz.x, sz.y) * 0.018, 10.0, 26.0)
	if which in ["play", "new"]:
		g = 4.0   # deux actions primaires côte à côte : ne jamais faire chevaucher leurs hitboxes
	if which in ["tutorial", "map", "editor", "options"]:
		g = 2.0   # quatre boutons côte à côte : conserver des zones tactiles distinctes
	return r.grow(g)

func _begin_demo_session(attract_mode := false, start_z := 0.0) -> void:
	if _savedCampaignMode == "":
		_savedCampaignMode = _campaignMode
		_savedTitleSelection = _titleSelection
		_savedInfiniteLives = game.infiniteLives
	demo = true
	_attract = attract_mode
	game.infiniteLives = false
	_set_campaign_mode("infinite")
	game.start_game(1, start_z)
	_demoReplay.reset()

func _return_demo_to_title() -> void:
	demo = false
	_attract = false
	var restore_mode := _savedCampaignMode
	var restore_selection := _savedTitleSelection
	var restore_lives := _savedInfiniteLives
	_savedCampaignMode = ""
	_savedTitleSelection = ""
	game.infiniteLives = restore_lives
	if restore_mode != "":
		_set_campaign_mode(restore_mode)
	if restore_selection in ["episode2", "episode3"]:
		_titleSelection = restore_selection
		_request_hud_refresh()
	game.status = "title"
	game.events.clear()
	inp.launch = false
	inp.restart = false
	inp.quit = false
	inp.advance = false
	inp.advanceFast = false
	inp.throttle = 0.0
	_titleSinceMs = Time.get_ticks_msec()

func _restart_demo_replay() -> void:
	game.infiniteLives = false
	_set_campaign_mode("infinite")
	game.start_game(1, 0.0)
	_demoReplay.reset()

func _drive_demo_input(dt: float) -> void:
	_demoStepped = true
	if game.stage() > DEMO_ATTRACT_LEVELS:
		_return_demo_to_title()
		return
	var n := maxi(1, int(round(maxf(dt, C.FIXED_DT) / C.FIXED_DT)))
	var evs: Array = []
	var old_human := DemoBot.human_speed
	var old_avoid := DemoBot.avoid_obstacles
	var old_speed := DemoBot.PAD_HUMAN_SPEED
	DemoBot.human_speed = true
	DemoBot.avoid_obstacles = true
	DemoBot.PAD_HUMAN_SPEED = DEMO_PAD_SPEED
	for _i in range(n):
		if game.stage() > DEMO_ATTRACT_LEVELS:
			DemoBot.human_speed = old_human
			DemoBot.avoid_obstacles = old_avoid
			DemoBot.PAD_HUMAN_SPEED = old_speed
			game.events = evs
			_return_demo_to_title()
			return
		if game.status == "gameover" or game.status == "win":
			_restart_demo_replay()
		DemoBot.demo_input(game, inp)
		game.step(C.FIXED_DT, inp)
		var demoLost := false
		for ev in game.events:
			if String(ev.get("type", "")) == "lose":
				demoLost = true
				break
		evs.append_array(game.events)
		if demoLost:
			_restart_demo_replay()
			break
	game.events = evs
	DemoBot.human_speed = old_human
	DemoBot.avoid_obstacles = old_avoid
	DemoBot.PAD_HUMAN_SPEED = old_speed

func _merge_hybrid_keyboard_input() -> void:
	var kx := (1.0 if Input.is_key_pressed(KEY_RIGHT) else 0.0) - (1.0 if Input.is_key_pressed(KEY_LEFT) else 0.0)
	var ky := (1.0 if Input.is_key_pressed(KEY_DOWN) else 0.0) - (1.0 if Input.is_key_pressed(KEY_UP) else 0.0)
	inp.paddleX = clampf(inp.paddleX + kx * 0.04, -1.0, 1.0)
	inp.paddleY = clampf(inp.paddleY + ky * 0.04, -1.0, 1.0)
	if Input.is_key_pressed(DesktopControls.BOOST_KEY):
		inp.advance = true
		inp.advanceFast = true
		inp.throttle = C.FAST_FACTOR
	elif Input.is_key_pressed(DesktopControls.ADVANCE_KEY):
		inp.advance = true
		inp.throttle = maxf(inp.throttle, 1.0)
	if _just(KEY_SPACE):
		inp.launch = true
	if _just(KEY_P):
		inp.pauseToggle = true
	if _just(KEY_R):
		inp.restart = true

func _gather_input(dt: float) -> void:
	if _adminPanel != null and _adminPanel.visible:
		_reset_onboarding_input()
		_titleSinceMs = Time.get_ticks_msec()
		return
	if _just(KEY_F1) and _editor != null:
		_editor.toggle()
	if _just(KEY_M):
		_set_sound_enabled(bool(profile.get("muted", false)))
	if _paywallOpen:
		inp.advance = false
		inp.advanceFast = false
		inp.throttle = 0.0
		inp.launch = false
		inp.restart = false
		inp.pauseToggle = false
		inp.menuStart = 0
		if _just(KEY_ESCAPE):
			_close_paywall()
		elif _just(KEY_ENTER) or _just(KEY_SPACE):
			_buy_paywall_product()
		elif _just(KEY_R):
			_restore_store_purchases()
		return
	if _demoCompletion.is_celebrating() and game != null and String(game.status) == "win":
		_reset_onboarding_input()
		var return_to_title := _just(KEY_ESCAPE)
		var show_offer := _pendingTap or _just(KEY_ENTER) or _just(KEY_SPACE)
		_pendingTap = false
		if return_to_title:
			_finish_demo_completion_to_title()
		elif show_offer:
			_open_demo_completion_offer()
		return
	if _tutorialMode and (_tutorialComplete or _tutorialFailed):
		_reset_onboarding_input()
		if _just(KEY_R):
			_start_tutorial_run()
		elif _just(KEY_ESCAPE):
			_exit_tutorial_to_title()
		elif _just(KEY_ENTER) or _just(KEY_SPACE):
			if _tutorialComplete:
				_start_campaign_mode("generated")
			else:
				_start_tutorial_run()
		return
	if _tutorialOpen and String(game.status) in ["title", "intro"]:
		inp.advance = false
		inp.advanceFast = false
		inp.throttle = 0.0
		inp.launch = false
		inp.restart = false
		inp.pauseToggle = false
		inp.menuStart = 0
		_titleSinceMs = Time.get_ticks_msec()
		if _just(KEY_ESCAPE):
			_tutorialOpen = false
		elif _just(KEY_ENTER) or _just(KEY_SPACE):
			_start_tutorial_run()
		return
	if _editorQuitRequested:
		inp.quit = true
		_editorQuitRequested = false
	if _editor != null and _editor.active:
		inp.advance = false
		inp.advanceFast = false
		inp.throttle = 0.0
		inp.launch = false
		inp.restart = false
		inp.pauseToggle = false
		inp.menuStart = 0
		return
	if _web_site_covering_game():
		if _attract and demo:
			_return_demo_to_title()
		inp.advance = false
		inp.advanceFast = false
		inp.throttle = 0.0
		inp.launch = false
		inp.restart = false
		inp.pauseToggle = false
		inp.menuStart = 0
		_titleSinceMs = Time.get_ticks_msec()
		return
	if _just(KEY_F9):
		demo = not demo
		_attract = false
		if demo:
			_begin_demo_session(false)
		else:
			_return_demo_to_title()
	# MODE ATTRACT (arcade) : démo lancée par inactivité. Un VRAI toucher du joueur la quitte → retour titre.
	if _attract and demo:
		# clic souris Mac : _pendingTap couvre le clic ÉCLAIR (press+release dans la même frame,
		# _lmbDown déjà retombé quand on arrive ici) ; _lmbDown couvre le clic maintenu.
		if _touches.size() > 0 or _just(KEY_SPACE) or _just(DesktopControls.ADVANCE_KEY) or _just(DesktopControls.BOOST_KEY) or _just(DesktopControls.LAYOUT_KEY) or _lmbDown or _pendingTap or _trackpadAdvanceT > 0.0 or _trackpadBoostT > 0.0:
			_return_demo_to_title()
			_touches.clear()
			_lmbDown = false
			_pendingTap = false
			_trackpadAdvanceT = 0.0
			_trackpadBoostT = 0.0
			_trackpadHeat = 0.0
			return
		_drive_demo_input(dt)
		return
	if demo:                            # démo --demo (ligne de commande)
		_drive_demo_input(dt)
		if _just(KEY_R):
			inp.restart = true
		return
	if _chapterMapOpen and String(game.status) in ["title", "intro"]:
		inp.advance = false
		inp.advanceFast = false
		inp.throttle = 0.0
		inp.launch = false
		inp.restart = false
		inp.pauseToggle = false
		inp.menuStart = 0
		_titleSinceMs = Time.get_ticks_msec()
		var previous_chapter := _just(KEY_LEFT)
		previous_chapter = _just(KEY_UP) or previous_chapter
		var next_chapter := _just(KEY_RIGHT)
		next_chapter = _just(KEY_DOWN) or next_chapter
		if _just(KEY_ESCAPE):
			_chapterMapOpen = false
			_request_hud_refresh()
		elif _just(KEY_ENTER) or _just(KEY_SPACE):
			_play_selected_chapter()
		elif previous_chapter or next_chapter:
			var chapter_count := CampaignMap.chapter_count(_campaign_stage_count(_campaignMode))
			if chapter_count > 0:
				_chapterSelected = clampi(_chapterSelected + (-1 if previous_chapter else 1), 1, chapter_count)
				_request_hud_refresh()
		return
	if _just(DesktopControls.LAYOUT_KEY) and _layout_switch_visible():
		_toggle_layout_mode()
		_titleSinceMs = Time.get_ticks_msec()
		inp.advance = false
		inp.advanceFast = false
		inp.throttle = 0.0
		inp.launch = false
		inp.restart = false
		inp.pauseToggle = false
		inp.menuStart = 0
		return
	# Écran titre inactif : au bout de 10 s RÉELLES sans toucher, on passe en DÉMO automatiquement (attract).
	if game.status == "title":
		if _just(KEY_C) and _title_can_resume_checkpoint() and _resume_checkpoint_run():
			return
		if _just(KEY_N) and _title_can_resume_checkpoint():
			_start_title_selection()
			return
		if _just(KEY_T):
			_tutorialOpen = true
			_optionsOpen = false
			_paywallOpen = false
			_titleSinceMs = Time.get_ticks_msec()
			_request_hud_refresh()
			return
		if _just(KEY_1):
			_select_title_mode("episode1")
			_start_title_selection()
			return
		if _just(KEY_2):
			_select_title_mode("episode2")
			return
		if _just(KEY_3):
			_select_title_mode("episode3")
			return
		if _just(KEY_4):
			_select_title_mode("infinite")
			_start_title_selection()
			return
		if _just(KEY_5):
			_start_campaign_mode("daily")
			return
		if _web_site_overlay_active() or _optionsOpen or _tutorialOpen or _paywallOpen:
			_titleSinceMs = Time.get_ticks_msec()
		elif _titleSinceMs < 0:
			_titleSinceMs = Time.get_ticks_msec()
		elif not _uargs.has("--no-attract") and Time.get_ticks_msec() - _titleSinceMs >= ATTRACT_IDLE_MS:
			_titleSinceMs = -1
			# La DÉMO attract joue l'infini pendant 20 stages, avec la vraie physique et retour titre.
			# Le choix courant du joueur (levels perso ou official) est restauré dès qu'il touche.
			_begin_demo_session(true)
			return
	elif game.status != "intro":
		_titleSinceMs = -1
	# === TACTILE === SIMPLE : 1 doigt maintenu vise + avance ; arrêt au relâchement hors boost explicite.
	# CLASSIC par défaut : 1 doigt vise · 2 avancent · 3 boostent.
	if _firstTouch != -1:
		_tapT += dt
	_touchBoostT = maxf(0.0, _touchBoostT - dt)
	var nt: int = _touches.size()
	if nt > 0:
		var vp := get_viewport().get_visible_rect().size
		if _firstTouch != -1 and _touches.has(_firstTouch):
			var f: Vector2 = _touches[_firstTouch]
			inp.paddleX = clampf(_dragPad.x + (f.x - _dragFrom.x) / maxf(vp.x, 1.0) * 3.0, -1.0, 1.0)
			inp.paddleY = clampf(_dragPad.y + (f.y - _dragFrom.y) / maxf(vp.y, 1.0) * 3.0, -1.0, 1.0)
		var touch_drive: Dictionary = MobileControls.drive(_touchControls, _touchMode, String(game.status), nt, _touchBoostT, C.FAST_FACTOR)
		inp.advance = bool(touch_drive.advance)
		inp.advanceFast = bool(touch_drive.fast)
		inp.throttle = float(touch_drive.throttle)
		if _pendingTap:
			_pendingTap = false
			inp.launch = true
		_merge_hybrid_keyboard_input()
		return
	if _touchMode:
		var released_drive: Dictionary = MobileControls.drive(_touchControls, _touchMode, String(game.status), 0, _touchBoostT, C.FAST_FACTOR)
		inp.advance = bool(released_drive.advance)
		inp.advanceFast = bool(released_drive.fast)
		inp.throttle = float(released_drive.throttle)
		if _pendingTap:
			_pendingTap = false
			inp.launch = true
		_merge_hybrid_keyboard_input()
		return
	_trackpadAdvanceT = maxf(0.0, _trackpadAdvanceT - dt)
	_trackpadBoostT = maxf(0.0, _trackpadBoostT - dt)
	_trackpadHeat = maxf(0.0, _trackpadHeat - dt * 1.7)
	var kx := (1.0 if Input.is_key_pressed(KEY_RIGHT) else 0.0) - (1.0 if Input.is_key_pressed(KEY_LEFT) else 0.0)
	var ky := (1.0 if Input.is_key_pressed(KEY_DOWN) else 0.0) - (1.0 if Input.is_key_pressed(KEY_UP) else 0.0)
	if _mousePos.is_finite() and Time.get_ticks_msec() - _mouseMs < 1500:
		# La raquette suit la souris en ABSOLU (bords écran = bords couloir) ; le clavier reprend
		# la main 1,5 s après le dernier mouvement souris (les deux cohabitent).
		var vpm := get_viewport().get_visible_rect().size
		inp.paddleX = clampf(_mousePos.x / maxf(vpm.x, 1.0) * 2.0 - 1.0, -1.0, 1.0)
		inp.paddleY = clampf(_mousePos.y / maxf(vpm.y, 1.0) * 2.0 - 1.0, -1.0, 1.0)
	inp.paddleX = clampf(inp.paddleX + kx * 0.04, -1.0, 1.0)
	inp.paddleY = clampf(inp.paddleY + ky * 0.04, -1.0, 1.0)
	var trackpad_go := _trackpadAdvanceT > 0.0
	var trackpad_fast := _trackpadBoostT > 0.0
	var right_down := Input.is_mouse_button_pressed(MOUSE_BUTTON_RIGHT)
	var keyboard_drive := DesktopControls.drive(
		Input.is_key_pressed(DesktopControls.ADVANCE_KEY),
		Input.is_key_pressed(DesktopControls.BOOST_KEY)
	)
	var fast := right_down or bool(keyboard_drive.get("fast", false)) or trackpad_fast
	var go := Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT) or right_down or bool(keyboard_drive.get("advance", false)) or trackpad_go
	inp.throttle = (C.FAST_FACTOR if fast else 1.0) if go else 0.0
	inp.advance = go
	inp.advanceFast = fast and go
	if _just(KEY_SPACE) or _pendingTap:
		_pendingTap = false
		inp.launch = true
	if _just(KEY_R):
		inp.restart = true
	if _just(KEY_P):
		inp.pauseToggle = true
