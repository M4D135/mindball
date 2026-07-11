## Fin de la demo gratuite en deux temps.
##
## La victoire et sa recompense restent visibles avant toute proposition
## commerciale. Une action explicite ouvre ensuite l'offre ; fermer cette offre
## termine le parcours et renvoie au menu.
class_name RicocheyDemoCompletionFlow
extends RefCounted

enum State {
	IDLE,
	CELEBRATION,
	OFFER,
}

var state := State.IDLE


static func should_arm(player_run: bool, status: String, uses_demo_pack: bool) -> bool:
	return player_run and status == "win" and uses_demo_pack


func arm() -> void:
	state = State.CELEBRATION


func open_offer() -> bool:
	if state != State.CELEBRATION:
		return false
	state = State.OFFER
	return true


func clear() -> void:
	state = State.IDLE


func is_celebrating() -> bool:
	return state == State.CELEBRATION


func is_offer() -> bool:
	return state == State.OFFER
