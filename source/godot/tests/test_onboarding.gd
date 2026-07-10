## Test headless du tutoriel en trois étapes et de ses agrégats locaux.
extends SceneTree

const Flow := preload("res://platform/onboarding_flow.gd")
const Metrics := preload("res://platform/onboarding_metrics.gd")
const TEST_PATH := "user://test_onboarding_metrics.json"

var failures := 0


func check(condition: bool, label: String) -> void:
	if not condition:
		failures += 1
		printerr("❌ ", label)


func _write_raw(path: String, content: String) -> void:
	var file := FileAccess.open(path, FileAccess.WRITE)
	check(file != null, "écriture brute disponible")
	if file != null:
		file.store_string(content)
		file.close()


func _init() -> void:
	check(Flow.next_step(Flow.STEP_LAUNCH, "cleared") == Flow.STEP_LAUNCH, "ordre: pas de porte avant lancement")
	check(Flow.next_step(Flow.STEP_LAUNCH, "launch") == Flow.STEP_AIM, "étape 1: lancement")
	check(Flow.next_step(Flow.STEP_AIM, "aim") == Flow.STEP_BOOST, "étape 2: mouvement de visée")
	check(Flow.next_step(Flow.STEP_AIM, "cleared") == Flow.STEP_BOOST, "étape 2: porte comme validation de secours")
	check(Flow.next_step(Flow.STEP_BOOST, "", true) == Flow.STEP_COMPLETE, "étape 3: boost")
	check(Flow.next_step(Flow.STEP_COMPLETE, "launch", true) == Flow.STEP_COMPLETE, "état complet stable")

	var data := Metrics.normalize({"tutorial": {"starts": -8, "best_step": 99, "steps": "cassé"}})
	check(int(data["tutorial"]["starts"]) == 0, "normalisation compteur négatif")
	check(int(data["tutorial"]["best_step"]) == 3, "normalisation meilleure étape")
	check((data["tutorial"]["steps"] as Array).size() == 3, "normalisation trois étapes")

	data = Metrics.tutorial_started(data)
	for step in range(3):
		data = Metrics.tutorial_step_started(data, step)
		data = Metrics.tutorial_step_completed(data, step, 1000 + step * 250)
	data = Metrics.tutorial_finished(data, "completed", 4500)
	check(int(data["tutorial"]["starts"]) == 1, "tutoriel démarré")
	check(int(data["tutorial"]["completed"]) == 1, "tutoriel terminé")
	check(int(data["tutorial"]["steps"][2]["completed"]) == 1, "troisième étape terminée")

	data = Metrics.first_minute_started(data)
	for event_name in ["launch", "first_gate", "boost", "loss"]:
		data = Metrics.first_minute_event(data, event_name)
	data = Metrics.first_minute_finished(data, "survived", 60000)
	check(int(data["first_minute"]["runs"]) == 1, "première minute démarrée")
	check(int(data["first_minute"]["first_gates"]) == 1, "première porte comptée")
	check(int(data["first_minute"]["survived"]) == 1, "minute survécue")
	check(Metrics.summary(data).contains("TUTO 1/1 (100%)"), "résumé local lisible")

	Metrics.clear(TEST_PATH)
	check(Metrics.save(data, TEST_PATH), "sauvegarde métriques")
	var loaded := Metrics.load(TEST_PATH)
	check(int(loaded["tutorial"]["completed"]) == 1, "roundtrip tutoriel")
	check(int(loaded["first_minute"]["boosts"]) == 1, "roundtrip première minute")
	_write_raw(TEST_PATH, "{ corrompu")
	var recovered := Metrics.load(TEST_PATH)
	check(int(recovered["tutorial"]["completed"]) == 1, "récupération backup")
	Metrics.clear(TEST_PATH)
	check(not FileAccess.file_exists(TEST_PATH), "nettoyage métriques")

	if failures == 0:
		print("✅ ONBOARDING: 3 étapes + métriques locales + recovery")
		quit(0)
	else:
		print("❌ ONBOARDING: %d échec(s)" % failures)
		quit(1)
