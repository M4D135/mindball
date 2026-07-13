## Contrat de QA iOS physique : préflight sans mutation, consentements explicites,
## matrice complète et preuves obligatoires avant tout verdict.
extends SceneTree

const MATRIX_PATH := "res://qa/ios_device_matrix.tsv"

var _ok := true


func _check(condition: bool, message: String) -> void:
	if not condition:
		_ok = false
		printerr("  ✗ " + message)


func _read(path: String) -> String:
	var file := FileAccess.open(path, FileAccess.READ)
	_check(file != null, "%s lisible" % path)
	if file == null:
		return ""
	var text := file.get_as_text()
	file.close()
	return text


func _initialize() -> void:
	var matrix := _read(MATRIX_PATH)
	var ids := {}
	var scope_counts := {"iphone": 0, "ipad": 0, "sandbox": 0, "capture": 0}
	var rows := 0
	var lines := matrix.split("\n", true)
	_check(lines.size() > 1, "matrice non vide")
	if lines.size() > 0:
		_check(String(lines[0]).trim_suffix("\r") == "id\tscope\tpriority\tarea\tscenario\texpected\tstatus\tevidence\tnotes", "en-tête TSV stable")
	for index in range(1, lines.size()):
		var line := String(lines[index]).trim_suffix("\r")
		if line == "":
			continue
		var columns := line.split("\t", true)
		_check(columns.size() == 9, "ligne %d à neuf colonnes" % (index + 1))
		if columns.size() != 9:
			continue
		var case_id := String(columns[0])
		var scope := String(columns[1])
		_check(not ids.has(case_id), "identifiant unique : %s" % case_id)
		ids[case_id] = true
		_check(scope_counts.has(scope), "scope autorisé : %s" % scope)
		if scope_counts.has(scope):
			scope_counts[scope] = int(scope_counts[scope]) + 1
		_check(String(columns[2]) in ["P0", "P1"], "priorité produit explicite : %s" % case_id)
		_check(String(columns[3]) != "" and String(columns[4]) != "" and String(columns[5]) != "", "scénario et attendu renseignés : %s" % case_id)
		_check(String(columns[6]) == "TODO", "template non pré-validé : %s" % case_id)
		_check(String(columns[7]) == "PENDING", "template sans fausse preuve : %s" % case_id)
		rows += 1

	_check(rows == 45, "45 cas physiques, sandbox et captures")
	_check(int(scope_counts["iphone"]) == 17, "17 cas iPhone")
	_check(int(scope_counts["ipad"]) == 10, "10 cas iPad")
	_check(int(scope_counts["sandbox"]) == 8, "8 cas services Apple sandbox")
	_check(int(scope_counts["capture"]) == 10, "10 captures système finales")
	for required_id in ["IPH-009", "IPH-014", "IPH-017", "IPD-005", "SBX-004", "SBX-008", "CAP-001", "CAP-010"]:
		_check(ids.has(required_id), "cas critique présent : %s" % required_id)

	var script := _read("res://ios-device-qa.sh")
	for token in [
		"devicectl list devices --json-output",
		"devicectl device info details",
		"ddiServicesAvailable",
		"security find-identity",
		"openssl x509",
		"GNXSSCX5F5",
		"--admin",
		"build-ios-admin/RicocheyAdmin.xcodeproj",
		"com.m4d135.ricochey.admin",
		"--allow-provisioning-updates",
		"--allow-device-registration",
		"--allow-device-registration exige aussi --allow-provisioning-updates",
		"embedded.mobileprovision",
		"validate-session",
		"PREUVE ABSENTE",
		"--store-capture",
		"--store-shot=$STORE_SHOT",
		'if [[ -n "$STORE_SHOT" || -n "$LAYOUT" ]]',
	]:
		_check(script.contains(token), "pipeline contient %s" % token)
	_check(script.contains("Par défaut, aucune écriture n'est faite dans le compte Apple"), "préflight annoncé sans mutation")
	_check(script.contains('local xcode_args=("-quiet")') and not script.contains('"${provisioning_args[@]}"'), "build signé compatible Bash macOS sans tableau vide")
	_check(not script.contains("00008130-"), "aucun UDID personnel codé en dur")
	_check(not script.contains("--capture-rehearsal") and not script.contains('launch_args+=("--shot")'), "lancement physique sans faux mode PREVIEW")

	var docs_root := ProjectSettings.globalize_path("res://").path_join("../../docs").simplify_path()
	var workflow := _read(docs_root.path_join("IOS_DEVICE_QA.md"))
	_check(workflow.contains("signé Apple Development et installé") and workflow.contains("aucune validation tactile ou thermique"), "signature/installation prouvées sans survendre la recette")
	_check(workflow.contains("Xcode `26.6`, SDK iOS `26.5`") and workflow.contains("iOS `27.0` bêta"), "écart SDK/appareil tracé")
	_check(workflow.contains("GNXSSCX5F5") and workflow.contains("Team ID"), "Team ID réelle tracée")
	_check(workflow.contains("--admin") and workflow.contains("RicocheyAdmin"), "installation Admin documentée")
	_check(workflow.contains("VPN et gestion de l’appareil") and workflow.contains("Faire confiance"), "approbation initiale du développeur documentée")
	_check(workflow.contains("developer.apple.com/support/xcode/"), "support Xcode Apple cité")
	_check(workflow.contains("limite le nombre d’appareils enregistrables"), "coût d'enregistrement appareil expliqué")
	_check(workflow.contains("Un `TODO`, `FAIL`, `BLOCKED`, une preuve vide ou un chemin absent interdit le verdict final"), "go/no-go à preuves documenté")

	var verifier := _read("res://verify-admin-artifact.sh")
	_check(verifier.contains("ios_device_matrix\\.tsv") and verifier.contains("ios-device-qa\\.sh") and verifier.contains("DEVICE-QA-STRIP OK"), "pipeline et matrice absents des paquets publics")

	print("✅ IOS DEVICE QA: préflight sûr + 45 cas + preuves bloquantes" if _ok else "❌ IOS DEVICE QA")
	quit(0 if _ok else 1)
