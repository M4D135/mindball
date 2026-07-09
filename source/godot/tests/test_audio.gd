## Test HEADLESS structurel de la couche audio procédurale (platform/audio.gd).
## But = NON-RÉGRESSION : ça compile, ça s'instancie, ça joue TOUS les SoundType pour plusieurs
## matériaux / vitesses / profondeurs SANS exception et SANS crash. La QUALITÉ sonore n'est PAS
## testée (l'audio ne s'entend pas en headless : driver « Dummy »).
## Lancer : ~/bin/godot --headless --path . --script res://tests/test_audio.gd
extends SceneTree

const AudioFx := preload("res://platform/audio.gd")

# Tous les SoundType émis par le cœur (cf core/game.gd _emit + web SoundType).
var _types: Array[String] = [
	"launch", "wallX", "wallY", "far", "gate", "obstacle", "break",
	"electric", "paddle", "powerup", "levelup", "lose", "gameover", "win",
]

func _initialize() -> void:
	var fx := AudioFx.new()
	get_root().add_child(fx)   # déclenche _ready() → création du pool d'AudioStreamPlayer

	# A) play() direct : tous les matériaux 0..4, en variant vitesse/profondeur/X.
	#    On itère le MATÉRIAU à l'extérieur + délai 30ms entre passes pour contourner le debounce
	#    (même type rejoué <25ms = ignoré) et exercer ainsi CHAQUE branche de timbre.
	for mat in range(5):
		var speed := 200.0 + float(mat) * 380.0    # 200..1720
		var depth := float(mat) * 800.0            # 0..3200
		var x := -300.0 + float(mat) * 150.0       # pan gauche→droite
		for t in _types:
			fx.play(t, mat, speed, depth, x)
		OS.delay_msec(30)

	# B) cas limites de profondeur/vitesse (atténuation + pitch extrêmes).
	for t in _types:
		fx.play(t, 0, 0.0, 0.0, 0.0)
		fx.play(t, 4, 1850.0, 3400.0, 360.0)
		fx.play(t, 2, 9999.0, 9999.0, -9999.0)     # hors-bornes : doit rester clampé, pas crasher
		OS.delay_msec(30)

	# C) play_event() avec la forme EXACTE du Dictionary émis par le cœur.
	for t in _types:
		var ev := {"type": t, "depth": 1200.0, "speed": 900.0, "x": 120.0, "y": 0.0, "points": 0, "mat": 3}
		fx.play_event(ev)
	OS.delay_msec(30)

	# D) garde muted : aucune lecture, aucune erreur.
	fx.set_muted(true)
	fx.play("wallX", 0, 500.0, 0.0, 0.0)
	fx.play_event({"type": "gate", "depth": 0.0, "speed": 0.0, "x": 0.0, "y": 0.0, "points": 0, "mat": 1})
	fx.set_muted(false)

	# E) timbres de raquette selon le skin équipé.
	for m in ["iron", "gold", "wood", "glass", "gem", "plasma"]:
		fx.set_material(m)
		fx.play("paddle", 0, 700.0, 0.0, 0.0)
		OS.delay_msec(30)

	# F) entrées dégénérées : type vide / inconnu / dict vide → no-op silencieux, pas de crash.
	fx.play("", 0, 0.0, 0.0)
	fx.play("inconnu_xyz", 0, 0.0, 0.0)
	fx.play_event({})

	# G) ANTI-GC : le cache pré-rend un stream une seule fois puis le REJOUE (même objet, zéro
	#    réallocation). Un son DÉTERMINISTE (sans bruit) rejoué à l'identique DOIT réutiliser le cache.
	var fx2 := AudioFx.new()
	get_root().add_child(fx2)
	# "gate" est déterministe (pas de bruit) : mêmes paramètres → même clé → même AudioStreamWAV.
	fx2.play("gate", 0, 800.0, 400.0, 40.0)
	OS.delay_msec(30)
	var cache: Dictionary = fx2._sfx_cache
	assert(cache.size() == 1, "le 1er event doit peupler le cache (1 entrée)")
	var keys := cache.keys()
	var first_stream = cache[keys[0]]
	fx2.play("gate", 0, 800.0, 400.0, 40.0)   # rejoué à l'identique
	OS.delay_msec(30)
	assert(cache.size() == 1, "un event identique ne DOIT PAS créer de 2e entrée (réutilisation)")
	assert(cache[keys[0]] == first_stream, "le stream rejoué doit être le MÊME objet (aucune réallocation)")
	assert(first_stream is AudioStreamWAV, "le cache doit contenir des AudioStreamWAV pré-rendus")

	print("✅ AUDIO GODOT OK")
	quit(0)
