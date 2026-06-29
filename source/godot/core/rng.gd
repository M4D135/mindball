## RNG.gd — PRNG déterministe, PORT BIT-EXACT du web (src/core/level.ts).
## mulberry32 + hashSeed (FNV-1a). Indispensable : mêmes (index, seed) → MÊMES niveaux
## que la version TS (les garde-fous d'atteignabilité reposent dessus).
## Arithmétique 32 bits non signée émulée sur les int 64 bits de GDScript.
class_name RNG
extends RefCounted

const M := 0xFFFFFFFF

## Multiplication 32 bits (= Math.imul de JS), via découpage 16 bits pour éviter
## l'overflow du produit (2^32 × 2^32 dépasse l'int 64 bits signé).
static func imul(a: int, b: int) -> int:
	a &= M
	b &= M
	var ah := (a >> 16) & 0xFFFF
	var al := a & 0xFFFF
	var bh := (b >> 16) & 0xFFFF
	var bl := b & 0xFFFF
	return (al * bl + ((((ah * bl + al * bh) & M) << 16) & M)) & M

## FNV-1a (= hashSeed de JS) : texte → uint32. Bit-exact avec JS charCodeAt pour TOUT seed :
## on itère les UNITÉS UTF-16 (to_utf16_buffer, little-endian 2 octets/unité) — pas les code-points
## (unicode_at). Pour l'ASCII, code-point == unité UTF-16 → résultat IDENTIQUE au port précédent
## (golden TS préservé). Pour un seed accentué/emoji, on boucle sur les mêmes unités que JS (paires
## de substitution incluses) au lieu d'un seul code-point → divergence cross-runtime corrigée.
static func hash_seed(text: String) -> int:
	var h := 2166136261
	var bytes := text.to_utf16_buffer()
	var n := bytes.size() / 2
	for i in n:
		var u := (int(bytes[i * 2 + 1]) << 8) | int(bytes[i * 2])   # UTF-16 LE unit
		h = (h ^ u) & M
		h = imul(h, 16777619)
	return h & M

## RNG d'un chunk : même amorçage que genChunk (level.ts).
static func chunk_rng(s: int, seed: int) -> RNG:
	return RNG.new((imul(s + 1, 1013904223) ^ seed) & M)

var a: int

func _init(seed: int) -> void:
	a = seed & M

## Prochain flottant dans [0, 1) — mulberry32.
func next() -> float:
	a = (a + 0x6d2b79f5) & M
	var t := imul(a ^ (a >> 15), 1 | a)
	t = ((t + imul(t ^ (t >> 7), 61 | t)) & M) ^ t
	t &= M
	return float((t ^ (t >> 14)) & M) / 4294967296.0
