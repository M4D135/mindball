## Garde d'accès aux outils de développement Ricochey.
## Le code seul n'est jamais une frontière de sécurité : le runtime doit aussi
## être un build debug natif ou une page Web explicitement ouverte sur localhost.
class_name RicocheyAdminAccess
extends RefCounted

const CODE_HASH := "9ab4572156bc032ee44cf6bc84377eb3357c028582eb009c8bfc56b59138f1aa"


static func normalize_code(value: String) -> String:
	return value.strip_edges().to_upper()


static func validate_code(value: String) -> bool:
	return normalize_code(value).sha256_text() == CODE_HASH


static func runtime_allowed(debug_build: bool, web_runtime: bool, local_web_request: bool, admin_feature := false) -> bool:
	if web_runtime:
		return local_web_request and admin_feature
	return debug_build
