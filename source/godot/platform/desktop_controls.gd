## Contrat clavier desktop unique. Les trois touches sont volontairement
## distinctes et testées pour empêcher le retour de l'ancien doublon D/boost.
class_name DesktopControls
extends RefCounted

const ADVANCE_KEY := KEY_Q
const BOOST_KEY := KEY_S
const LAYOUT_KEY := KEY_D


static func drive(advance_pressed: bool, boost_pressed: bool, layout_pressed: bool = false) -> Dictionary:
	return {
		"advance": advance_pressed or boost_pressed,
		"fast": boost_pressed,
		"layout": layout_pressed,
	}
