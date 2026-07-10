## platform/audio.gd — Couche audio PROCÉDURALE (port libre de web/src/platform/audio.ts).
##
## Synthèse 100% GDScript, zéro fichier : chaque SoundType est rendu en PCM 16-bit stéréo
## (AudioStreamWAV) puis joué par un pool d'AudioStreamPlayer en round-robin. On NE clone pas
## WebAudio à l'identique (pas de DSP temps-réel / convolver) — on reconstruit la « bille d'acier
## Amiga » : tons + enveloppe attaque/décroissance exponentielle + bruit, timbre des rebonds variable
## selon le MATÉRIAU (0=métal 1=verre 2=bois 3=pierre 4=cristal), pitch modulé par speed/depth,
## panoramique stéréo selon X.
##
## Pourquoi AudioStreamWAV (PCM pré-rendu) plutôt qu'AudioStreamGenerator (push_buffer) :
##  - robuste en HEADLESS (driver audio « Dummy ») : play() est un no-op sûr, pas de thread de mix
##    ni de playback actif requis, donc aucun crash sans sortie audio ;
##  - déterministe et simple : on calcule le buffer entier d'un coup.
##
## API publique (pour câblage dans main.gd) :
##   var fx := AudioFx.new(); add_child(fx)              # le pool se crée dans _ready()
##   fx.play_event(ev: Dictionary)                       # lit ev.type/mat/speed/depth/x
##   fx.play(type: String, mat: int, speed: float, depth: float, x := 0.0)
##   fx.set_muted(b: bool)  /  var muted: bool
##   fx.set_material(m: String)                          # matière de la raquette (rebond "paddle")
class_name AudioFx
extends Node

const C := preload("res://core/constants.gd")

const SAMPLE_RATE := 22050      # ~résolution Amiga, suffisant et léger
const POOL_SIZE := 16           # voix simultanées (multiball + combos)
const DEBOUNCE_MS := 25         # anti-mitraillette : même type rejoué <25ms = ignoré
const MASTER := 0.6             # gain master (monté pour l'iPhone)
const FADE_MS := 4.0            # fondu de fin de buffer (anti-clic/pop, imperceptible)

# ── Cache anti-GC iOS ────────────────────────────────────────────────────────
# Les AudioStreamWAV sont PRÉ-RENDUS puis MÉMORISÉS : rejouer un event ne réalloue plus de
# PackedByteArray/PackedFloat32Array ni ne repasse par la synthèse (osc/exp/sin par échantillon).
# Les paramètres CONTINUS (atténuation distance, énergie vitesse, panoramique) sont QUANTIFIÉS en
# paliers fins (variation de volume/pan <1 dB, inaudible) pour rendre le cache réutilisable.
# Les sons à composante ALÉATOIRE (bruit) gardent une petite banque de N variantes pré-rendues
# (tirées au sort à la lecture) → on conserve la variation sans regénérer à chaque frappe.
const SFX_VARIANTS := 4         # taille de la banque de variantes pour les sons à bruit
const SFX_CACHE_MAX := 256      # borne mémoire : au-delà, on vide le cache (re-chauffe à la volée)
const Q_AT := 0.1               # palier de quantification de l'atténuation distance
const Q_SP := 0.05              # palier de quantification de l'énergie vitesse
const Q_PAN := 0.2              # palier de quantification du panoramique stéréo
# Types dont le timbre contient du BRUIT (randf) → banque de variantes plutôt qu'un rendu unique.
const _NOISE_TYPES := {
	"paddle": true, "cleared": true, "break": true, "electric": true, "launch": true, "lose": true,
}

# Formes d'onde
const W_SINE := 0
const W_SQUARE := 1
const W_TRI := 2
const W_SAW := 3
const W_NOISE := 4

var muted := false
var _material := "iron"         # fer/gold/wood/glass/gem/plasma → timbre du rebond raquette
var _music: AudioStreamPlayer = null   # musique d'ambiance — écran TITRE UNIQUEMENT (règle David)

var _pool: Array[AudioStreamPlayer] = []
var _next := 0
var _last := {}                 # type -> dernier Time.get_ticks_msec()
var _sfx_cache := {}            # clé (type|matière|at|sp|pan|variante) -> AudioStreamWAV pré-rendu

func _ready() -> void:
	_ensure_pool()
	_setup_echo()

## ÉCHO / RÉVERB DE TUNNEL sur le bus Master → les rebonds métal résonnent dans le couloir.
func _setup_echo() -> void:
	var bus := AudioServer.get_bus_index("Master")
	if bus < 0 or AudioServer.get_bus_effect_count(bus) > 0:
		return
	# SUBTIL : juste un soupçon de réverb tunnel — PAS de delay/feedback qui bouait le son sec de la raquette.
	var rev := AudioEffectReverb.new()
	rev.room_size = 0.55
	rev.damping = 0.55
	rev.spread = 0.5
	rev.wet = 0.10        # très léger → le son SEC modal domine (celui que David aime)
	rev.dry = 1.0
	AudioServer.add_bus_effect(bus, rev)
	# LIMITEUR de bus (anti-CLIPPING inter-sons) : plusieurs impacts simultanés ne saturent plus la sortie.
	var lim := AudioEffectLimiter.new()
	lim.ceiling_db = -0.5
	lim.threshold_db = -3.0
	lim.soft_clip_db = 2.0
	AudioServer.add_bus_effect(bus, lim)

## Crée le pool d'AudioStreamPlayer à la demande (robuste quel que soit le timing de _ready,
## notamment dans un SceneTree headless de test).
func _ensure_pool() -> void:
	if not _pool.is_empty():
		return
	for i in POOL_SIZE:
		var p := AudioStreamPlayer.new()
		p.bus = "Master"
		add_child(p)
		_pool.append(p)

# ───────────────────────────── API publique ─────────────────────────────

func set_muted(b: bool) -> void:
	muted = b
	if b:
		# Le bouton SON NON doit être instantané : coupe aussi les SFX déjà lancés.
		for player in _pool:
			player.stop()
		if _music != null and _music.playing:
			_music.stop()

func set_material(m: String) -> void:
	_material = m

## Musique = écran TITRE uniquement (règle David : pas de musique en jeu). status ∈ {title,intro} → joue.
func set_music_mode(status: String) -> void:
	_ensure_music()
	if _music == null:
		return
	var want := (status == "title" or status == "intro") and not muted
	if want:
		if _music.is_inside_tree() and not _music.playing:
			_music.play()
	elif _music.playing:
		_music.stop()

func _ensure_music() -> void:
	if _music != null:
		return
	_music = AudioStreamPlayer.new()
	_music.bus = "Master"
	_music.volume_db = -3.0
	_music.stream = _build_music_loop()
	add_child(_music)

## Boucle synthwave procédurale (Am–F–C–G) : basse + arpège, rendue une fois en WAV bouclé.
func _build_music_loop() -> AudioStreamWAV:
	var step := 0.4
	var n := int(16.0 * step * SAMPLE_RATE) + 1
	var buf := PackedFloat32Array()
	buf.resize(n)
	var chords := [
		{"root": 55.0, "tones": [220.0, 261.63, 329.63]},   # Am
		{"root": 43.65, "tones": [174.61, 220.0, 261.63]},  # F
		{"root": 65.41, "tones": [261.63, 329.63, 392.0]},  # C
		{"root": 49.0, "tones": [196.0, 246.94, 293.66]},   # G
	]
	var voices: Array = []
	for bar in range(4):
		var ch: Dictionary = chords[bar]
		var t0 := float(bar) * 4.0 * step
		voices.append({"f": ch["root"], "dur": step * 1.7, "wave": W_TRI, "vol": 0.5, "sweep": -1.0, "at": t0, "detune": 0.0})
		voices.append({"f": ch["root"], "dur": step * 1.7, "wave": W_TRI, "vol": 0.42, "sweep": -1.0, "at": t0 + 2.0 * step, "detune": 0.0})
		var tones: Array = ch["tones"]
		for sidx in range(4):
			voices.append({"f": float(tones[sidx % tones.size()]), "dur": step * 0.85, "wave": W_SINE, "vol": 0.2, "sweep": -1.0, "at": t0 + float(sidx) * step, "detune": 6.0})
	for v in voices:
		_mix_voice(buf, v)
	var stream := _build_stream(buf, 0.0)
	stream.loop_mode = AudioStreamWAV.LOOP_FORWARD
	stream.loop_begin = 0
	stream.loop_end = n - 1
	return stream

func play_event(ev: Dictionary) -> void:
	var t := String(ev.get("type", ""))
	var mat := int(ev.get("mat", 0))
	var speed := float(ev.get("speed", 0.0))
	var depth := float(ev.get("depth", 0.0))
	var x := float(ev.get("x", 0.0))
	play(t, mat, speed, depth, x)

func play(type: String, mat: int, speed: float, depth: float, x := 0.0) -> void:
	if muted or type == "":
		return
	var now := Time.get_ticks_msec()
	if _last.has(type) and now - int(_last[type]) < DEBOUNCE_MS:
		return
	_last[type] = now

	# Quantification des paramètres CONTINUS → clés de cache réutilisables (écart de niveau <1 dB).
	var at := snappedf(clampf(1.0 - depth / C.DRAW_DISTANCE, 0.12, 1.0), Q_AT)   # atténuation distance
	var sp := snappedf(clampf(0.55 + speed / 2600.0, 0.55, 1.1), Q_SP)          # énergie selon vitesse
	var pan := snappedf(clampf(x / float(C.HALF_W), -1.0, 1.0), Q_PAN)          # panoramique stéréo

	# Les sons à bruit tirent une variante dans leur banque pré-rendue ; les autres sont déterministes.
	var variant := (randi() % SFX_VARIANTS) if _NOISE_TYPES.has(type) else 0
	# Seul "paddle" dépend de la matière (skin équipé) ; les autres timbres l'ignorent.
	var mkey := _material if type == "paddle" else ""
	var key := "%s|%s|%d|%d|%d|%d" % [type, mkey, roundi(at * 1000.0), roundi(sp * 1000.0), roundi(pan * 1000.0), variant]

	var stream: AudioStreamWAV = _sfx_cache.get(key)
	if stream == null:
		var voices := _build_voices(type, mat, at, sp)
		if voices.is_empty():
			return
		stream = _render_voices(voices, pan)
		if stream == null:
			return
		_cache_put(key, stream)
	_play_stream(stream)

## Construit la liste de voix (recette de synthèse) d'un event. Retourne [] si le type est inconnu.
func _build_voices(type: String, mat: int, at: float, sp: float) -> Array:
	var voices: Array = []
	match type:
		"wallX":    _bounce_mat(voices, mat, 112.0, 0.32 * at * sp)  # graves : acier profond
		"wallY":    _bounce_mat(voices, mat, 98.0, 0.32 * at * sp)
		"gate":     _bounce_mat(voices, mat, 84.0, 0.44 * at * sp)   # dalle, matériau variable
		"obstacle": _bounce_mat(voices, mat, 124.0, 0.42 * at * sp)
		"far":      _v(voices, 165.0, 0.22, W_TRI, 0.5 * at)
		"break":    _crumble(voices, at)
		"electric": _zap(voices, at)
		"paddle":   _mat_bounce(voices)                              # timbre selon skin équipé
		"perfect":  _arp(voices, [784.0, 1047.0, 1319.0], 0.06, W_SINE, 0.42)  # franchissement PARFAIT : carillon brillant
		"cleared":  _whoosh(voices, at)   # FRANCHISSEMENT d'une ouverture : le geste central devient audible
		"launch":   _launch(voices)   # détente mécanique + ping métallique (même famille que la raquette)
		"powerup":  _arp(voices, [523.0, 659.0, 784.0], 0.07, W_TRI, 0.4)
		"levelup":  _arp(voices, [523.0, 784.0, 1047.0], 0.08, W_SQUARE, 0.4)
		"lose":     _lose(voices)     # chute grave adoucie (le saw brut était agressif)
		"gameover": _arp(voices, [330.0, 247.0, 165.0, 110.0], 0.18, W_SAW, 0.42)
		"win":      _arp(voices, [392.0, 523.0, 659.0, 784.0, 1047.0], 0.12, W_SQUARE, 0.42)
	return voices

## Mémorise un stream, en vidant le cache s'il dépasse la borne mémoire (re-chauffe transparente).
func _cache_put(key: String, stream: AudioStreamWAV) -> void:
	if _sfx_cache.size() >= SFX_CACHE_MAX:
		_sfx_cache.clear()
	_sfx_cache[key] = stream

# ───────────────────────────── Timbres ─────────────────────────────

## Rebond bille sur mur/obstacle : TOUJOURS l'impact MODAL acier (même caractère que la raquette,
## version courte) — les variantes verre/bois/pierre/cristal par zone sont RETIRÉES (retour David
## « nul ») : UN seul caractère sonore, seule la HAUTEUR (base) et le volume varient par type d'impact.
func _bounce_mat(voices: Array, _mat: int, base: float, vol: float) -> void:
	_v(voices, base * 13.0, 0.0012, W_SINE, vol * 0.5, base * 8.0)   # clic dur
	_v(voices, base, 0.34, W_SINE, vol, -1.0, 0.0, 3.0)             # mode 1 (fondamentale)
	_v(voices, base * 2.756, 0.20, W_SINE, vol * 0.52)             # mode 2.756
	_v(voices, base * 5.404, 0.11, W_SINE, vol * 0.28)            # mode 5.404

## Rebond sur la raquette : TOUJOURS le TING MODAL acier (celui que David aime). Le timbre ne suit
## PLUS la matière/le décor — c'était LA cause du « le bruit change en cours de jeu puis devient
## pourri » : dès que l'ambiance changeait, set_material basculait vers des variantes pauvres.
func _mat_bounce(voices: Array) -> void:
	# ACIER : impact MODAL réaliste (clic + burst d'attaque + modes inharmoniques d'une plaque
	# métallique : ratios 1/2.756/5.404/8.933/13.34, décroissances par mode) — recette Codex.
	_v(voices, 4200.0, 0.0012, W_SINE, 0.30, 2600.0)         # clic dur acier (pitch drop)
	_v(voices, 0.0, 0.006, W_NOISE, 0.40)                    # burst d'attaque
	_v(voices, 210.0, 1.30, W_SINE, 0.54, -1.0, 0.0, 3.0)    # mode 1 (fondamentale, décroît lent)
	_v(voices, 579.0, 0.70, W_SINE, 0.30, -1.0, 0.001, 4.0)  # mode 2.756
	_v(voices, 1135.0, 0.42, W_SINE, 0.19, -1.0, 0.001, 6.0) # mode 5.404
	_v(voices, 1876.0, 0.24, W_SINE, 0.12, -1.0, 0.002, 5.0) # mode 8.933
	_v(voices, 2801.0, 0.14, W_SINE, 0.07, -1.0, 0.002, 4.0) # mode 13.34

## WHOOSH du chas d'aiguille : souffle court + ping qui S'ÉLOIGNE (sweep descendant) — discret,
## même famille sobre que le reste (pas de nouvelle « couleur » sonore, juste de l'air qui passe).
func _whoosh(voices: Array, at: float) -> void:
	_v(voices, 0.0, 0.12, W_NOISE, 0.20 * at)                      # souffle bref
	_v(voices, 620.0, 0.16, W_SINE, 0.16 * at, -260.0)             # ping qui file au loin (descend)
	_v(voices, 1240.0, 0.10, W_SINE, 0.08 * at, -420.0, 0.02)      # harmonique discrète

func _crumble(voices: Array, at: float) -> void:
	_v(voices, 0.0, 0.05, W_NOISE, 0.38 * at)                     # attaque SÈCHE (le coup)
	_v(voices, 0.0, 0.16, W_NOISE, 0.5 * at)                      # bruit filtré (lowpass interne)
	_v(voices, 90.0, 0.18, W_TRI, 0.35 * at)                      # corps grave
	_v(voices, 1135.0, 0.14, W_SINE, 0.24 * at, -1.0, 0.01, 5.0)  # ÉCLATS métalliques (mêmes modes que la raquette)
	_v(voices, 1876.0, 0.10, W_SINE, 0.18 * at, -1.0, 0.02, 6.0)

func _zap(voices: Array, at: float) -> void:
	_v(voices, 0.0, 0.12, W_NOISE, 0.42 * at)
	_v(voices, 2400.0, 0.10, W_SAW, 0.16 * at, 300.0)             # décharge qui PLONGE (vraie étincelle)
	_v(voices, 96.0, 0.10, W_SQUARE, 0.20 * at)                   # buzz grave bref

## LANCEMENT : détente mécanique (souffle + thump court) + ping des modes de la raquette → cohérent.
func _launch(voices: Array) -> void:
	_v(voices, 0.0, 0.05, W_NOISE, 0.22)
	_v(voices, 140.0, 0.09, W_TRI, 0.40, 60.0)
	_v(voices, 579.0, 0.16, W_SINE, 0.30, -1.0, 0.01, 4.0)
	_v(voices, 1135.0, 0.10, W_SINE, 0.15, -1.0, 0.015, 5.0)

## PERTE DE VIE : chute grave (tri, moins criard que le saw) + choc sourd — triste sans être strident.
func _lose(voices: Array) -> void:
	_v(voices, 0.0, 0.10, W_NOISE, 0.26)
	_v(voices, 220.0, 0.30, W_TRI, 0.5, 70.0)
	_v(voices, 330.0, 0.22, W_SINE, 0.26, 110.0, 0.03)

func _arp(voices: Array, freqs: Array, step: float, wave: int, vol: float) -> void:
	for i in freqs.size():
		_v(voices, float(freqs[i]), step * 0.95, wave, vol, -1.0, float(i) * step)

## Ajoute une voix. sweep<0 = pas de glissando ; detune en cents (>0 ⇒ oscillateur jumeau "fat").
func _v(voices: Array, f: float, dur: float, wave: int, vol: float, sweep := -1.0, at := 0.0, detune := 0.0) -> void:
	voices.append({"f": f, "dur": dur, "wave": wave, "vol": vol, "sweep": sweep, "at": at, "detune": detune})

# ───────────────────────────── Rendu PCM ─────────────────────────────

## Rend la liste de voix en un AudioStreamWAV (synthèse + limiteur doux + fondu anti-clic).
## Ne joue RIEN : le stream est destiné à être mis en cache puis rejoué via _play_stream().
func _render_voices(voices: Array, pan: float) -> AudioStreamWAV:
	if voices.is_empty():
		return null
	var end := 0.0
	for v in voices:
		end = maxf(end, float(v["at"]) + float(v["dur"]))
	var n := int(ceil(end * SAMPLE_RATE)) + 1
	if n < 1:
		return null
	var buf := PackedFloat32Array()
	buf.resize(n)
	for v in voices:
		_mix_voice(buf, v)
	# LIMITEUR DOUX (anti-CLIPPING) : les voix s'additionnent (impacts simultanés → >1.0 = distorsion
	# dure). tanh = compression progressive : transparent à faible niveau, arrondi propre quand ça tape.
	for i in range(buf.size()):
		buf[i] = tanh(buf[i] * 1.1) * 0.85
	# FONDU DE FIN (anti-clic) : la décroissance exponentielle s'arrête à ~0.7 % d'amplitude, pas à
	# zéro → petit « pop » en fin de buffer. Un fondu de 4 ms ramène proprement à zéro, inaudible.
	_apply_tail_fade(buf)
	return _build_stream(buf, pan)

## Rejoue un stream (mis en cache) via le pool round-robin. En headless (player hors arbre) : no-op sûr.
func _play_stream(stream: AudioStreamWAV) -> void:
	_ensure_pool()
	var p := _pool[_next]
	_next = (_next + 1) % POOL_SIZE
	p.stream = stream
	# Headless / pas de sortie audio : le player n'est pas dans l'arbre → on prépare le stream
	# mais on NE déclenche pas la lecture (évite l'erreur « Playback ... inside the scene tree »).
	if p.is_inside_tree():
		p.stop()
		p.play()

## Fondu linéaire sur les dernières FADE_MS du buffer → supprime le clic de coupure de fin d'enveloppe.
func _apply_tail_fade(buf: PackedFloat32Array) -> void:
	var fade := mini(buf.size(), maxi(1, int(FADE_MS / 1000.0 * SAMPLE_RATE)))
	var base := buf.size() - fade
	for i in fade:
		buf[base + i] *= 1.0 - float(i) / float(fade)

func _mix_voice(buf: PackedFloat32Array, v: Dictionary) -> void:
	var f0 := float(v["f"])
	var dur := float(v["dur"])
	var wave := int(v["wave"])
	var vol := float(v["vol"])
	var sweep := float(v["sweep"])
	var at := float(v["at"])
	var detune := float(v["detune"])

	var start := int(at * SAMPLE_RATE)
	var count := int(dur * SAMPLE_RATE)
	if count < 1:
		return
	var atk := maxi(1, int(0.005 * SAMPLE_RATE))
	var det_ratio := pow(2.0, detune / 1200.0)
	var twin := detune > 0.0 and wave != W_NOISE

	var phase := 0.0
	var phase2 := 0.0
	var lp := 0.0
	var size := buf.size()

	for i in count:
		var idx := start + i
		if idx < 0 or idx >= size:
			continue
		# enveloppe : attaque linéaire 5ms puis décroissance exponentielle
		var env := 0.0
		if i < atk:
			env = float(i) / float(atk)
		else:
			env = exp(-5.0 * float(i - atk) / float(maxi(1, count - atk)))
		env *= vol
		# fréquence (glissando exponentiel f0→sweep)
		var t := float(i) / float(count)
		var f := f0
		if sweep > 0.0 and f0 > 0.0:
			f = f0 * pow(sweep / f0, t)
		# échantillon principal
		var s := _osc(wave, phase, lp)
		if wave == W_NOISE:
			lp = s  # _osc renvoie l'état lowpass mis à jour pour le bruit
		buf[idx] += s * env
		phase = fposmod(phase + f / float(SAMPLE_RATE), 1.0)
		# oscillateur jumeau désaccordé (corps métallique "fat")
		if twin:
			var s2 := _osc(wave, phase2, lp)
			buf[idx] += s2 * env
			phase2 = fposmod(phase2 + f * det_ratio / float(SAMPLE_RATE), 1.0)

## Renvoie un échantillon -1..1. Pour le bruit, `lp_state` sert d'état lowpass 1-pôle (passé/retourné).
func _osc(wave: int, phase: float, lp_state: float) -> float:
	match wave:
		W_SQUARE:
			return 1.0 if phase < 0.5 else -1.0
		W_TRI:
			return 4.0 * absf(phase - 0.5) - 1.0
		W_SAW:
			return 2.0 * phase - 1.0
		W_NOISE:
			var nz := randf() * 2.0 - 1.0
			return lp_state + 0.25 * (nz - lp_state)
		_:
			return sin(TAU * phase)

func _build_stream(buf: PackedFloat32Array, pan: float) -> AudioStreamWAV:
	var ln := buf.size()
	var bytes := PackedByteArray()
	bytes.resize(ln * 4)  # stéréo 16-bit entrelacé : 4 octets / frame
	# pan équi-puissance : centre ⇒ gain 1.0 sur chaque canal
	var lg := sqrt(0.5 * (1.0 - pan)) * 1.41421356
	var rg := sqrt(0.5 * (1.0 + pan)) * 1.41421356
	for i in ln:
		var s := clampf(buf[i] * MASTER, -1.0, 1.0)
		var l := int(clampf(s * lg, -1.0, 1.0) * 32767.0)
		var r := int(clampf(s * rg, -1.0, 1.0) * 32767.0)
		bytes.encode_s16(i * 4, l)
		bytes.encode_s16(i * 4 + 2, r)
	var stream := AudioStreamWAV.new()
	stream.format = AudioStreamWAV.FORMAT_16_BITS
	stream.mix_rate = SAMPLE_RATE
	stream.stereo = true
	stream.data = bytes
	return stream
