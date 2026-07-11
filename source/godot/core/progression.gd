## Progression.gd — PORT 1:1 de la LOGIQUE PURE de src/core/progression.ts.
## Profil persistant (vies/best stage, éclats/shards, XP/niveau, skins, succès, difficulté)
## + sanitisation anti-corruption (un profil falsifié/purgé NE DOIT JAMAIS crasher).
## La persistance disque (user://) est une étape PLATEFORME, hors de ce module :
## ici on n'expose que to_dict()/from_dict() (sérialisation pure).
##
## ⚠️ Profil = Dictionary (mêmes champs/défauts que l'interface Profile du TS).
## Accès Dictionary -> Variant : on type explicitement / on wrappe int()/float() pour
## rester compatible "warnings = errors" (cf rng.gd / test_level.gd).
class_name Progression
extends RefCounted

const PerformanceMedals := preload("res://core/performance_medals.gd")
const CampaignMap := preload("res://core/campaign_map.gd")

# --- Bornes de sécurité (identiques au TS) ---
const MAX_SCALAR := 1000000000000   # 1e12 : runs/totalScore/wallsBroken
const MAX_CURRENCY := 1000000000    # 1e9  : shards/xp (borne aussi la boucle de level_info)
const MAX_STAGE := 5000000          # 5e6

# --- Budget de récompense par segment ---
# Le score Ricochey est volontairement explosif (combo, rebonds, reprises). Il reste un
# bonus de progression, mais sa contribution est plafonnée par stage pour empêcher de
# farmer monnaie et niveaux en répétant volontairement un même passage.
const SHARDS_PER_REWARD_STAGE := 6
const SHARD_SCORE_STEP := 3000
const SHARD_SCORE_CAP_PER_STAGE := 4
const XP_PER_REWARD_STAGE := 40
const XP_SCORE_STEP := 100
const XP_SCORE_CAP_PER_STAGE := 80

# --- Boutique : skins achetables avec les éclats (sink de la monnaie) ---
const BALL_SKINS := [
	{"name": "Acier", "color": [120, 150, 220], "price": 0, "material": "iron"},
	{"name": "Or", "color": [230, 190, 90], "price": 200, "material": "gold"},
	{"name": "Bois", "color": [170, 120, 70], "price": 300, "material": "wood"},
	{"name": "Verre", "color": [150, 220, 235], "price": 450, "material": "glass"},
	{"name": "Plasma", "color": [190, 110, 240], "price": 850, "material": "plasma"},
]
const PADDLE_SKINS := [
	{"name": "Blanc", "color": [228, 228, 232], "price": 0, "material": "iron"},
	{"name": "Cyan", "color": [120, 220, 255], "price": 150, "material": "glass"},
	{"name": "Ambre", "color": [240, 180, 80], "price": 300, "material": "gold"},
	{"name": "Bois", "color": [170, 120, 70], "price": 500, "material": "wood"},
	{"name": "Vert", "color": [120, 240, 140], "price": 750, "material": "gem"},
]

## Définitions des succès — ordre = ordre TS. La condition est portée dans _test_achievement.
const ACHIEVEMENT_DEFS := [
	{"id": "first", "name": "Première lueur"},
	{"id": "stage5", "name": "Stage 5"},
	{"id": "stage10", "name": "Stage 10"},
	{"id": "stage25", "name": "Stage 25"},
	{"id": "stage50", "name": "Stage 50"},
	{"id": "stage100", "name": "Palier 100"},
	{"id": "stage1000", "name": "Palier 1000"},
	{"id": "stage10000", "name": "Palier 10000"},
	{"id": "breaker", "name": "Casseur (50 murs)"},
	{"id": "rich", "name": "Collecteur (500 éclats)"},
	{"id": "lvl10", "name": "Niveau 10"},
]

# =====================================================================
#  Profil par défaut
# =====================================================================

## Profil neuf (= defaultProfile() du TS).
static func default_profile() -> Dictionary:
	return {
		"v": 1, "bestStage": 0, "bestCompletedStage": 0, "runs": 0, "shards": 0, "xp": 0, "totalScore": 0,
		"wallsBroken": 0, "achievements": [], "worldStars": {}, "reduceFlash": false, "muted": false,
		"haptics": true,
		"ballSkin": 0, "paddleSkin": 0, "ownedBall": [0], "ownedPaddle": [0], "difficulty": 1,
		"lastRunId": "", "stageMedals": {},
		"bestScores": {"official": 0, "generated": 0, "infinite": 0, "personal": 0},
	}

# =====================================================================
#  Helpers de coercition (émulent Number()/Math.floor()/Number.isFinite() de JS)
# =====================================================================

## Émule JS Number(v) : null->0, bool->0/1, num->num, "12.5"->12.5, ""->0,
## "abc"->NaN, [x]->Number(x), []->0, [a,b]->NaN, objet->NaN.
static func _js_number(v: Variant) -> float:
	match typeof(v):
		TYPE_NIL:
			return 0.0
		TYPE_BOOL:
			return 1.0 if v else 0.0
		TYPE_INT:
			return float(v)
		TYPE_FLOAT:
			return v
		TYPE_STRING, TYPE_STRING_NAME:
			var s := String(v).strip_edges()
			if s == "":
				return 0.0
			if s.is_valid_float():
				return s.to_float()
			if s.is_valid_int():
				return float(s.to_int())
			return NAN
		TYPE_ARRAY:
			var arr: Array = v
			if arr.size() == 0:
				return 0.0
			if arr.size() == 1:
				return _js_number(arr[0])
			return NAN
		_:
			return NAN

## Entier borné (= intIn du TS) : floor(Number(v)) puis clamp[min,max], def si non fini.
static func _int_in(v: Variant, mn: int, mx: int, def: int) -> int:
	var n: float = floor(_js_number(v))
	if not is_finite(n):
		return def
	# clamp en FLOAT avant int() : évite l'overflow int64 sur une valeur géante (ex "1e100")
	# qui pourrait wrapper en négatif et clamper vers mn au lieu de mx.
	if n <= float(mn):
		return mn
	if n >= float(mx):
		return mx
	return int(n)

## Comme _int_in mais distingue clé ABSENTE (-> def, = `undefined` du TS) de clé null
## (-> Number(null)=0). Indispensable pour répliquer le comportement difficulty manquant=1.
static func _field(p: Dictionary, key: String, mn: int, mx: int, def: int) -> int:
	if not p.has(key):
		return def
	return _int_in(p[key], mn, mx, def)

## Identifiant technique du dernier segment crédité. Il ne contient aucune donnée joueur et
## empêche de doubler XP/éclats si l'app se ferme entre le profil et le nettoyage du checkpoint.
static func _run_id(v: Variant) -> String:
	if typeof(v) != TYPE_STRING:
		return ""
	var out := String(v).strip_edges()
	return out.substr(0, 96) if out.length() > 96 else out

static func _stage_medals(v: Variant) -> Dictionary:
	var out := {}
	if not v is Dictionary:
		return out
	var raw: Dictionary = v
	for raw_key in raw.keys():
		var key := String(raw_key)
		var parts := key.split(":", false, 1)
		if parts.size() != 2 or not String(parts[0]) in PerformanceMedals.MODES or not String(parts[1]).is_valid_int():
			continue
		var stage := clampi(String(parts[1]).to_int(), 1, MAX_STAGE)
		var code := _int_in(raw[raw_key], 0, 63, 0)
		if code > 0:
			out[PerformanceMedals.record_key(String(parts[0]), stage)] = code
	return out

static func _best_scores(v: Variant) -> Dictionary:
	var out := {"official": 0, "generated": 0, "infinite": 0, "personal": 0}
	if not v is Dictionary:
		return out
	var raw: Dictionary = v
	for mode in PerformanceMedals.MODES:
		out[mode] = _field(raw, mode, 0, MAX_SCALAR, 0)
	return out

## Ensemble d'entiers uniques bornés [0,maxIdx] + indices forcés, trié (= intSet du TS).
static func _int_set(v: Variant, max_idx: int, force: Array) -> Array[int]:
	var seen := {}
	for f in force:
		seen[int(f)] = true
	if v is Array:
		for x in (v as Array):
			var n: float = floor(_js_number(x))
			if is_finite(n) and n >= 0.0 and n <= float(max_idx):
				seen[int(n)] = true
	var keys := seen.keys()
	keys.sort()
	var out: Array[int] = []
	for k in keys:
		out.append(int(k))
	return out

static func _achievement_ids() -> Array:
	var ids: Array = []
	for d in ACHIEVEMENT_DEFS:
		ids.append(d["id"])
	return ids

# =====================================================================
#  Sanitisation : construit un profil VALIDE depuis des données arbitraires
# =====================================================================

## = normalizeProfile() du TS. Types, bornes et tableaux garantis. Jamais d'exception.
static func normalize_profile(raw: Variant) -> Dictionary:
	var p: Dictionary = raw if raw is Dictionary else {}

	# worldStars : Record<numéro de monde, étoiles 0..3>
	var world_stars := {}
	if p.has("worldStars") and p["worldStars"] is Dictionary:
		var ws: Dictionary = p["worldStars"]
		for k in ws.keys():
			var w: float = floor(_js_number(k))
			if is_finite(w) and w >= 0.0 and w <= float(MAX_STAGE):
				world_stars[int(w)] = _int_in(ws[k], 0, 3, 0)

	# achievements : uniquement des ids connus
	var valid_ids := _achievement_ids()
	var ach: Array = []
	if p.has("achievements") and p["achievements"] is Array:
		for x in (p["achievements"] as Array):
			if x is String and valid_ids.has(x):
				ach.append(x)

	var owned_ball := _int_set(p.get("ownedBall"), BALL_SKINS.size() - 1, [0])
	var owned_paddle := _int_set(p.get("ownedPaddle"), PADDLE_SKINS.size() - 1, [0])
	var ball_skin := _field(p, "ballSkin", 0, BALL_SKINS.size() - 1, 0)
	var paddle_skin := _field(p, "paddleSkin", 0, PADDLE_SKINS.size() - 1, 0)

	# reduceFlash : strict `=== true` (un 1 / "true" ne compte PAS).
	var reduce_flash := p.has("reduceFlash") and p["reduceFlash"] is bool and bool(p["reduceFlash"])
	# muted : réglage son persistant, strict bool comme reduceFlash.
	var is_muted := p.has("muted") and p["muted"] is bool and bool(p["muted"])
	# haptics : actif par défaut pour les anciens profils ; seuls de vrais booléens sont acceptés.
	var haptics_enabled := true
	if p.has("haptics") and p["haptics"] is bool:
		haptics_enabled = bool(p["haptics"])
	var stage_medals := _stage_medals(p.get("stageMedals", {}))
	var best_stage := _field(p, "bestStage", 0, MAX_STAGE, 0)
	# Migration sûre : bestStage était le stage atteint, donc bestStage-1 est
	# nécessairement terminé. Une médaille prouve aussi la validation du stage.
	var medal_completed := 0
	for medal_key in stage_medals.keys():
		var medal_parts := String(medal_key).split(":", false, 1)
		if medal_parts.size() == 2:
			medal_completed = maxi(medal_completed, String(medal_parts[1]).to_int())
	var inferred_completed := maxi(maxi(0, best_stage - 1), medal_completed)
	var best_completed := _field(p, "bestCompletedStage", 0, MAX_STAGE, inferred_completed)
	best_completed = maxi(best_completed, medal_completed)
	best_stage = maxi(best_stage, best_completed)

	return {
		"v": 1,
		"bestStage": best_stage,
		"bestCompletedStage": best_completed,
		"runs": _field(p, "runs", 0, MAX_SCALAR, 0),
		"shards": _field(p, "shards", 0, MAX_CURRENCY, 0),
		"xp": _field(p, "xp", 0, MAX_CURRENCY, 0),
		"totalScore": _field(p, "totalScore", 0, MAX_SCALAR, 0),
		"wallsBroken": _field(p, "wallsBroken", 0, MAX_SCALAR, 0),
		"achievements": ach,
		"worldStars": world_stars,
		"reduceFlash": reduce_flash,
		"muted": is_muted,
		"haptics": haptics_enabled,
		"ballSkin": ball_skin if owned_ball.has(ball_skin) else 0,
		"paddleSkin": paddle_skin if owned_paddle.has(paddle_skin) else 0,
		"ownedBall": owned_ball,
		"ownedPaddle": owned_paddle,
		"difficulty": _field(p, "difficulty", 0, 2, 1),
		"lastRunId": _run_id(p.get("lastRunId", "")),
		"stageMedals": stage_medals,
		"bestScores": _best_scores(p.get("bestScores", {})),
	}

# =====================================================================
#  Sérialisation pure (remplace l'accès localStorage du web)
# =====================================================================

## Snapshot sérialisable d'un profil (copie profonde). La persistance disque est plateforme.
static func to_dict(p: Dictionary) -> Dictionary:
	return p.duplicate(true)

## Reconstruit un profil VALIDE depuis un snapshot/JSON arbitraire (= normalisation).
static func from_dict(d: Variant) -> Dictionary:
	return normalize_profile(d)

# =====================================================================
#  Boutique
# =====================================================================

## Achète (si assez d'éclats) ou équipe un skin. MUTE le profil. true si action effectuée.
static func buy_or_equip(p: Dictionary, kind: String, idx: int) -> bool:
	if not kind in ["ball", "paddle"]:
		return false
	var cat: Array = BALL_SKINS if kind == "ball" else PADDLE_SKINS
	if idx < 0 or idx >= cat.size():
		return false
	var owned: Array = p["ownedBall"] if kind == "ball" else p["ownedPaddle"]
	if not owned.has(idx):
		var skin: Dictionary = cat[idx]
		var price := int(skin["price"])
		if int(p["shards"]) < price:
			return false
		p["shards"] = int(p["shards"]) - price
		owned.append(idx)
	if kind == "ball":
		p["ballSkin"] = idx
	else:
		p["paddleSkin"] = idx
	return true

# =====================================================================
#  Courbe de niveau (incassable : appelée chaque frame du titre)
# =====================================================================

## XP cumulée pour atteindre le niveau L = 150*L*(L-1). Entrée non finie/<=0 -> niveau 1.
## Boucle bornée (L < 200000) -> jamais de freeze même avec xp géant. Retourne
## {level:int, frac:float (0..1), cur:float, next:float}.
static func level_info(xp: float) -> Dictionary:
	if not is_finite(xp) or xp <= 0.0:
		return {"level": 1, "frac": 0.0, "cur": 0.0, "next": 300.0}
	var lv := 1
	while 150 * (lv + 1) * lv <= xp and lv < 200000:
		lv += 1
	var cur := float(150 * lv * (lv - 1))
	var nxt := float(150 * (lv + 1) * lv)
	return {"level": lv, "frac": clampf((xp - cur) / (nxt - cur), 0.0, 1.0), "cur": cur, "next": nxt}

## Condition d'un succès (porte les tests fléchés du TS).
static func _test_achievement(id: String, p: Dictionary) -> bool:
	match id:
		"first": return int(p["runs"]) >= 1
		"stage5": return int(p["bestStage"]) >= 5
		"stage10": return int(p["bestStage"]) >= 10
		"stage25": return int(p["bestStage"]) >= 25
		"stage50": return int(p["bestStage"]) >= 50
		"stage100": return int(p["bestStage"]) >= 100
		"stage1000": return int(p["bestStage"]) >= 1000
		"stage10000": return int(p["bestStage"]) >= 10000
		"breaker": return int(p["wallsBroken"]) >= 50
		"rich": return int(p["shards"]) >= 500
		"lvl10": return int(level_info(float(p["xp"]))["level"]) >= 10
	return false

# =====================================================================
#  Application d'une partie (= applyRun du TS) — MUTE le profil
# =====================================================================

## run = {score:num, stageReached:int (1-based), wallsBroken:int}.
## Retourne {shards:int, xp:int, leveledFrom:int, leveledTo:int, newRecord:bool,
## newAchievements:Array[String] (noms)}.
static func run_rewards(score: int, reward_stage: int) -> Dictionary:
	var safe_score := clampi(score, 0, MAX_SCALAR)
	var safe_stage := clampi(reward_stage, 1, MAX_STAGE)
	var score_shards := mini(floori(float(safe_score) / float(SHARD_SCORE_STEP)), safe_stage * SHARD_SCORE_CAP_PER_STAGE)
	var score_xp := mini(floori(float(safe_score) / float(XP_SCORE_STEP)), safe_stage * XP_SCORE_CAP_PER_STAGE)
	return {
		"shards": safe_stage * SHARDS_PER_REWARD_STAGE + score_shards,
		"xp": safe_stage * XP_PER_REWARD_STAGE + score_xp,
		"scoreShards": score_shards,
		"scoreXp": score_xp,
	}


static func apply_run(p: Dictionary, run: Dictionary) -> Dictionary:
	var before := int(level_info(float(p["xp"]))["level"])
	var score := _field(run, "score", 0, MAX_SCALAR, 0)
	var stage_reached := _field(run, "stageReached", 1, MAX_STAGE, 1)
	var reward_stage := _field(run, "rewardStage", 1, MAX_STAGE, stage_reached)
	var walls := _field(run, "wallsBroken", 0, MAX_SCALAR, 0)
	var rewards := run_rewards(score, reward_stage)
	var shards := int(rewards["shards"])
	var xp_gain := int(rewards["xp"])
	var new_record := stage_reached > int(p["bestStage"])

	p["runs"] = mini(MAX_SCALAR, int(p["runs"]) + 1)
	p["shards"] = mini(MAX_CURRENCY, int(p["shards"]) + shards)
	p["xp"] = mini(MAX_CURRENCY, int(p["xp"]) + xp_gain)
	p["totalScore"] = mini(MAX_SCALAR, int(p["totalScore"]) + score)
	p["wallsBroken"] = mini(MAX_SCALAR, int(p["wallsBroken"]) + walls)
	p["bestStage"] = maxi(int(p["bestStage"]), stage_reached)

	# étoiles par monde (un monde = 4 stages)
	var ws: Dictionary = p["worldStars"]
	var cur_world := int(floor(float(stage_reached - 1) / 4.0))
	for w in range(0, cur_world + 1):
		var stars := 3 if w < cur_world else mini(3, ((stage_reached - 1) % 4) + 1)
		var existing := int(ws.get(w, 0))
		ws[w] = maxi(existing, stars)

	var ach: Array = p["achievements"]
	var new_achievements: Array[String] = []
	for d in ACHIEVEMENT_DEFS:
		var id: String = d["id"]
		if not ach.has(id) and _test_achievement(id, p):
			ach.append(id)
			new_achievements.append(String(d["name"]))

	var after := int(level_info(float(p["xp"]))["level"])
	return {
		"shards": shards, "xp": xp_gain, "leveledFrom": before, "leveledTo": after,
		"newRecord": new_record, "newAchievements": new_achievements,
	}

## Total des étoiles accumulées (= totalStars du TS).
static func total_stars(p: Dictionary) -> int:
	var sum := 0
	var ws: Dictionary = p["worldStars"]
	for v in ws.values():
		sum += int(v)
	return sum

## Conserve le meilleur rang de CHAQUE axe pour un stage (un nouvel or ne peut jamais effacer
## un ancien or d'une autre catégorie). Retourne le gain net de points de médaille.
static func apply_stage_medals(p: Dictionary, mode: String, stage: int, code: int) -> Dictionary:
	var safe_mode := mode if mode in PerformanceMedals.MODES else "generated"
	var key := PerformanceMedals.record_key(safe_mode, stage)
	var records: Dictionary = p.get("stageMedals", {})
	var old_code := int(records.get(key, 0))
	var new_code := PerformanceMedals.best(old_code, code)
	records[key] = new_code
	p["stageMedals"] = records
	if new_code > 0:
		p["bestCompletedStage"] = maxi(int(p.get("bestCompletedStage", 0)), clampi(stage, 1, MAX_STAGE))
		p["bestStage"] = maxi(int(p.get("bestStage", 0)), int(p["bestCompletedStage"]))
	return {
		"key": key,
		"old": old_code,
		"code": new_code,
		"delta": PerformanceMedals.points(new_code) - PerformanceMedals.points(old_code),
		"improved": new_code != old_code,
	}

static func note_best_score(p: Dictionary, mode: String, score: int) -> bool:
	var safe_mode := mode if mode in PerformanceMedals.MODES else "generated"
	var scores: Dictionary = p.get("bestScores", _best_scores({}))
	var old_score := int(scores.get(safe_mode, 0))
	var next_score := clampi(score, 0, MAX_SCALAR)
	if next_score <= old_score:
		return false
	scores[safe_mode] = next_score
	p["bestScores"] = scores
	return true

static func best_score(p: Dictionary, mode: String) -> int:
	var scores: Dictionary = p.get("bestScores", {})
	return int(scores.get(mode if mode in PerformanceMedals.MODES else "generated", 0))

static func total_medal_points(p: Dictionary) -> int:
	var total := 0
	var records: Dictionary = p.get("stageMedals", {})
	for code in records.values():
		total += PerformanceMedals.points(int(code))
	return total

## Un chapitre = quatre stages. `current` désigne le chapitre du prochain stage jouable.
static func chapter_info(p: Dictionary, total_stages := 50) -> Dictionary:
	var model := CampaignMap.build(p, "generated", maxi(0, total_stages))
	return {
		"current": int(model.get("current", 0)),
		"count": int(model.get("count", 0)),
		"best_stage": int(model.get("best_stage", 0)),
		"best_completed_stage": int(model.get("best_completed_stage", 0)),
	}
