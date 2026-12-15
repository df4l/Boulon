# Vérifie, sans interface, que la GDExtension se charge dans Godot et répond.
# Lancé par scripts/run-godot-tests.sh.
extends SceneTree

const SUCCESS_MARKER := "==== BOULON : TESTS GODOT OK ===="

var _failures := 0


func _initialize() -> void:
	print("Godot ", Engine.get_version_info().string)

	var loaded := ClassDB.class_exists("BoulonAPI")
	_check(loaded, "la classe BoulonAPI est enregistrée par l'extension")
	if loaded:
		var version: String = ClassDB.class_call_static("BoulonAPI", "get_version")
		print("Boulon ", version)
		_check(version.split(".").size() == 3, "version au format MAJEUR.MINEUR.CORRECTIF")

		var xray := Vector3(1.5, 2.0, 3.25)
		var godot: Vector3 = ClassDB.class_call_static("BoulonAPI", "xray_to_godot", xray)
		_check(godot == Vector3(1.5, 2.0, -3.25), "xray_to_godot inverse l'axe Z")
		var back: Vector3 = ClassDB.class_call_static("BoulonAPI", "godot_to_xray", godot)
		_check(back == xray, "godot_to_xray annule xray_to_godot")

	if _failures == 0:
		print(SUCCESS_MARKER)
	else:
		printerr("%d vérification(s) en échec" % _failures)
	quit(0 if _failures == 0 else 1)


func _check(ok: bool, what: String) -> void:
	if ok:
		print("  [ OK ] ", what)
	else:
		_failures += 1
		printerr("  [FAIL] ", what)
