## StageCode.gd — PORT BIT-EXACT de web/src/core/stagecode.ts.
## Codes de stage RÉVERSIBLES : hash multiplicatif bijectif mod 2^32 (nombre d'or impair).
##   encode(seed, i) -> String  (base36, 7 caractères MAJUSCULES, zéro-paddé)
##   decode(seed, code) -> int  : index de stage 0-based, ou -1 si invalide/malformé.
##     (le TS renvoie number|null ; ici on retourne -1 comme sentinelle "null" — tout index
##      valide est >= 0, donc -1 est non ambigu.)
## Arithmétique 32 bits non signée émulée via RNG.imul / masque & M, comme rng.gd.
class_name StageCode
extends RefCounted

const RNG := preload("res://core/rng.gd")

const M := 0xFFFFFFFF
const CODE_MIX := 2654435761          # 0x9E3779B1 (nombre d'or 32-bit, impair => inversible mod 2^32)
const MAX_STAGE_INDEX := 5000000      # garde-fou (évite un saut absurde / OOM de génération)

# Chiffres base36 EN MAJUSCULES (équivaut à toString(36).toUpperCase() de JS).
const _DIGITS := "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ"

# Inverse multiplicatif de CODE_MIX mod 2^32 (= inv32(CODE_MIX) du TS), calculé paresseusement.
static var _code_mix_inv := -1

## inv32(a) du TS : x = imul(x, 2 - imul(a, x)) x5 (Newton, inverse impair mod 2^32).
static func _mix_inv() -> int:
	if _code_mix_inv < 0:
		var x: int = CODE_MIX
		for _i in 5:
			x = RNG.imul(x, 2 - RNG.imul(CODE_MIX, x))
		_code_mix_inv = x & M
	return _code_mix_inv

## uint32 -> base36 MAJUSCULE (= n.toString(36).toUpperCase() de JS).
static func _to_base36(n: int) -> String:
	if n == 0:
		return "0"
	var v: int = n & M
	var s := ""
	while v > 0:
		var d: int = v % 36
		s = _DIGITS[d] + s
		v = v / 36
	return s

## base36 -> int, sémantique parseInt(s, 36) de JS : lit les chiffres valides depuis le début,
## s'arrête au premier caractère invalide. Renvoie -1 si aucun chiffre valide (= NaN côté JS).
## (s est déjà trim + upper ; on n'accepte donc que 0-9 et A-Z.)
static func _parse_base36(s: String) -> int:
	var result := 0
	var any := false
	for i in s.length():
		var c: int = s.unicode_at(i)
		var d := -1
		if c >= 48 and c <= 57:        # '0'..'9'
			d = c - 48
		elif c >= 65 and c <= 90:      # 'A'..'Z' -> 10..35
			d = c - 55
		else:
			break
		result = result * 36 + d
		any = true
	return result if any else -1

## encodeStageCode(seedNum, i) -> code affichable.
static func encode(seed_num: int, i: int) -> String:
	var h: int = ((seed_num & M) ^ RNG.imul(i + 1, CODE_MIX)) & M
	return _to_base36(h).lpad(7, "0")

## decodeStageCode(seedNum, code) -> index 0-based, ou -1 si invalide/malformé.
static func decode(seed_num: int, code: String) -> int:
	var norm := code.strip_edges().to_upper()
	if norm.length() != 7:                      # tout code valide fait EXACTEMENT 7 car. (encode lpad 7) :
		return -1                               # rejette avant parse (anti-overflow sur chaîne très longue)
	var h: int = _parse_base36(norm)
	if h < 0:                                  # !Number.isFinite(h) côté JS
		return -1
	var i: int = (RNG.imul((h & M) ^ (seed_num & M), _mix_inv()) & M) - 1
	if i < 0 or i > MAX_STAGE_INDEX:
		return -1
	if encode(seed_num, i) != norm:            # intégrité : rejette tout code malformé
		return -1
	return i
