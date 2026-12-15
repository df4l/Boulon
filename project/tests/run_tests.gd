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

	if ClassDB.class_exists("XRayImporter"):
		_test_importer()
		_test_local_data()
	else:
		_check(false, "la classe XRayImporter est enregistrée par l'extension")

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


func _test_importer() -> void:
	var dir := OS.get_cache_dir().path_join("boulon-tests-%d" % OS.get_process_id())
	var importer: RefCounted = ClassDB.instantiate("XRayImporter")

	# Objet : repère converti (Z inversé), matériau, texture absente signalée.
	XRayTestWriter.object_file(dir.path_join("objects/props/box.object"))
	var mesh: ArrayMesh = importer.load_object(dir.path_join("objects/props/box.object"))
	_check(mesh != null, "load_object lit un objet synthétique (%s)" % importer.get_last_error())
	if mesh:
		_check(mesh.get_surface_count() == 1, "l'objet a une surface")
		var arrays := mesh.surface_get_arrays(0)
		var vertices: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
		var indices: PackedInt32Array = arrays[Mesh.ARRAY_INDEX]
		_check(vertices.size() == 4 and indices.size() == 6, "quatre sommets, deux triangles")
		_check(vertices.has(Vector3(0, 0, -1)), "le sommet X-Ray (0, 0, 1) devient (0, 0, -1) dans Godot")
		var material := mesh.surface_get_material(0) as StandardMaterial3D
		_check(material != null and material.cull_mode == BaseMaterial3D.CULL_DISABLED,
				"surface à deux faces : pas d'élimination des faces arrière")
		_check(Array(importer.get_warnings()).any(func(w): return w.contains("tex\\absente")),
				"la texture introuvable est signalée")

	_check(importer.load_object(dir.path_join("absent.object")) == null and importer.get_last_error() != "",
			"un fichier absent donne null et un message d'erreur")

	# Scène : objet placé et tourné, maillage retrouvé dans objects_root.
	importer.objects_root = dir.path_join("objects")
	XRayTestWriter.scene_files(dir.path_join("maps/test.level"))
	var scene: Node3D = importer.load_scene(dir.path_join("maps/test.level"))
	_check(scene != null, "load_scene lit une scène synthétique (%s)" % importer.get_last_error())
	if scene:
		var box := scene.get_node_or_null("scene_object/box_0000") as MeshInstance3D
		_check(box != null and box.mesh != null, "l'objet de la scène est un MeshInstance3D avec son maillage")
		if box:
			_check(box.transform.origin.is_equal_approx(Vector3(1, 2, -3)), "position convertie")
			# Un quart de tour de cap envoie l'axe X local vers +Z en X-Ray, donc -Z dans Godot.
			_check((box.transform.basis * Vector3(1, 0, 0)).is_equal_approx(Vector3(0, 0, -1)),
					"rotation convertie")
		scene.free()

	# Niveau compilé.
	XRayTestWriter.level_files(dir.path_join("levels/test"))
	var level: Node3D = importer.load_level(dir.path_join("levels/test"))
	_check(level != null, "load_level lit un niveau synthétique (%s)" % importer.get_last_error())
	if level:
		_check(level.get_child_count() == 1, "un lot par shader")
		var mi := level.get_child(0) as MeshInstance3D
		if mi:
			var arrays := mi.mesh.surface_get_arrays(0)
			var vertices: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
			var uvs: PackedVector2Array = arrays[Mesh.ARRAY_TEX_UV]
			_check(vertices.size() == 3 and vertices.has(Vector3(0, 0, -1)), "sommets du niveau convertis")
			_check(uvs.has(Vector2(0, 1)), "coordonnées de texture lues")
		level.free()

	_remove_dir(dir)


func _remove_dir(path: String) -> void:
	for sub in DirAccess.get_directories_at(path):
		_remove_dir(path.path_join(sub))
	for file in DirAccess.get_files_at(path):
		DirAccess.remove_absolute(path.path_join(file))
	DirAccess.remove_absolute(path)


# Fichiers du SDK et du jeu, s'ils sont fournis (voir tests/data/test_local_data.cpp).
func _test_local_data() -> void:
	var sdk := OS.get_environment("BOULON_SDK")
	var gamedata := OS.get_environment("BOULON_GAMEDATA")
	if sdk.is_empty() or gamedata.is_empty():
		print("  (données locales ignorées : BOULON_SDK et BOULON_GAMEDATA non définis)")
		return
	var importer: RefCounted = ClassDB.instantiate("XRayImporter")
	importer.texture_roots = PackedStringArray([sdk.path_join("gamedata/textures"), gamedata.path_join("textures")])
	importer.objects_root = sdk.path_join("rawdata/objects")

	var scene: Node3D = importer.load_scene(sdk.path_join("maps/mp_atp.level"))
	_check(scene != null, "scène mp_atp du SDK (%s)" % importer.get_last_error())
	if scene:
		var objects := scene.get_node("scene_object")
		_check(objects.get_child_count() == 361, "361 objets dans mp_atp")
		_check(objects.get_children().all(func(n): return n is MeshInstance3D), "tous les objets ont un maillage")
		_check(not Array(importer.get_warnings()).any(func(w): return w.begins_with("texture")),
				"toutes les textures de mp_atp sont trouvées")
		scene.free()

	var level: Node3D = importer.load_level(gamedata.path_join("levels/l01_escape"))
	_check(level != null, "niveau compilé l01_escape (%s)" % importer.get_last_error())
	if level:
		_check(level.get_child_count() > 300, "l01_escape : plus de 300 lots")
		_check(importer.get_warnings().is_empty(), "l01_escape : aucun avertissement")
		level.free()
