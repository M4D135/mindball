## PerformanceMedals — évaluation pure et portable d'un stage terminé.
## Trois axes indépendants : temps, précision (sauvetages PERFECT) et efficacité
## (nombre de ricochets raquette). Chaque axe conserve son meilleur rang local.
class_name PerformanceMedals
extends RefCounted

const NONE := 0
const BRONZE := 1
const SILVER := 2
const GOLD := 3
const MODES := ["official", "generated", "infinite", "personal"]
const MAX_STAGE := 5000000


static func record_key(mode: String, stage: int) -> String:
	return "%s:%d" % [mode if mode in MODES else "generated", clampi(stage, 1, MAX_STAGE)]


static func _death_cap(rank: int, deaths: int) -> int:
	if deaths >= 2:
		return mini(rank, BRONZE)
	if deaths == 1:
		return mini(rank, SILVER)
	return rank


static func time_rank(elapsed_ms: int, budget_ms: int, deaths := 0) -> int:
	var budget := maxi(1, budget_ms)
	var ratio := float(maxi(0, elapsed_ms)) / float(budget)
	var rank := GOLD if ratio <= 0.45 else (SILVER if ratio <= 0.75 else BRONZE)
	return _death_cap(rank, maxi(0, deaths))


static func precision_rank(paddle_hits: int, perfects: int, deaths := 0) -> int:
	var hits := maxi(0, paddle_hits)
	var clutch := clampi(perfects, 0, hits)
	var rank := BRONZE
	if hits > 0 and clutch >= 2 and float(clutch) / float(hits) >= 0.35:
		rank = GOLD
	elif clutch >= 1:
		rank = SILVER
	return _death_cap(rank, maxi(0, deaths))


static func rebound_rank(stage: int, rebounds: int, deaths := 0) -> int:
	# La cible s'assouplit lentement avec la campagne : les niveaux tardifs contiennent
	# davantage d'obstacles sans rendre l'or mathématiquement impossible.
	var target := 5 + ceili(float(maxi(1, stage)) / 4.0)
	var count := maxi(0, rebounds)
	var rank := GOLD if count <= target else (SILVER if count <= target * 2 else BRONZE)
	return _death_cap(rank, maxi(0, deaths))


## Code compact 0..63 : 2 bits par médaille (temps, précision, ricochets).
static func pack(time: int, precision: int, rebounds: int) -> int:
	return clampi(time, NONE, GOLD) | (clampi(precision, NONE, GOLD) << 2) | (clampi(rebounds, NONE, GOLD) << 4)


static func unpack(code: int) -> Dictionary:
	var safe := clampi(code, 0, 63)
	return {
		"time": safe & 3,
		"precision": (safe >> 2) & 3,
		"rebounds": (safe >> 4) & 3,
	}


static func best(first: int, second: int) -> int:
	var a := unpack(first)
	var b := unpack(second)
	return pack(
		maxi(int(a["time"]), int(b["time"])),
		maxi(int(a["precision"]), int(b["precision"])),
		maxi(int(a["rebounds"]), int(b["rebounds"]))
	)


static func points(code: int) -> int:
	var medals := unpack(code)
	return int(medals["time"]) + int(medals["precision"]) + int(medals["rebounds"])


static func evaluate(stage: int, elapsed_ms: int, budget_ms: int, paddle_hits: int, perfects: int, rebounds: int, deaths := 0) -> Dictionary:
	var time := time_rank(elapsed_ms, budget_ms, deaths)
	var precision := precision_rank(paddle_hits, perfects, deaths)
	var rebound := rebound_rank(stage, rebounds, deaths)
	var code := pack(time, precision, rebound)
	return {
		"time": time,
		"precision": precision,
		"rebounds": rebound,
		"code": code,
		"points": points(code),
	}


static func rank_name(rank: int) -> String:
	return ["—", "BRONZE", "ARGENT", "OR"][clampi(rank, NONE, GOLD)]
