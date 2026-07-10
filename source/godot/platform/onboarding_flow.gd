## OnboardingFlow — machine d'états pure du tutoriel jouable.
## Aucun accès scène/input/disque : le même contrat sert au Web et aux exports natifs.
class_name OnboardingFlow
extends RefCounted

const STEP_LAUNCH := 0
const STEP_AIM := 1
const STEP_BOOST := 2
const STEP_COMPLETE := 3
const STEP_COUNT := 3


static func normalize_step(value: int) -> int:
	return clampi(value, STEP_LAUNCH, STEP_COMPLETE)


static func next_step(current: int, event_name: String = "", boost_active := false) -> int:
	var step := normalize_step(current)
	match step:
		STEP_LAUNCH:
			if event_name == "launch":
				return STEP_AIM
		STEP_AIM:
			if event_name in ["aim", "paddle", "cleared"]:
				return STEP_BOOST
		STEP_BOOST:
			if boost_active:
				return STEP_COMPLETE
	return step


static func step_key(step: int) -> String:
	match normalize_step(step):
		STEP_LAUNCH:
			return "launch"
		STEP_AIM:
			return "aim"
		STEP_BOOST:
			return "boost"
	return "complete"
