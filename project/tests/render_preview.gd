extends SceneTree
## Contrôle visuel : charge un fichier X-Ray, le rend depuis une caméra et enregistre une
## image PNG. Godot doit tourner avec une fenêtre (pas en --headless).
##
##   BOULON_SDK=… BOULON_GAMEDATA=… godot --path project --resolution 960x540 \
##       --script res://tests/render_preview.gd -- <type> <chemin> <sortie.png> <caméra> <cible>
##
## <type> : object, scene ou level ; <caméra> et <cible> : « x,y,z » dans le repère de Godot.
## Les textures sont cherchées dans $BOULON_SDK/gamedata/textures puis
## $BOULON_GAMEDATA/textures, les objets des scènes dans $BOULON_SDK/rawdata/objects.

var _frames := 0
var _output := ""


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() != 5:
		printerr("usage : -- <object|scene|level> <chemin> <sortie.png> <x,y,z caméra> <x,y,z cible>")
		quit(2)
		return
	var sdk := OS.get_environment("BOULON_SDK")
	var gamedata := OS.get_environment("BOULON_GAMEDATA")
	var importer: RefCounted = ClassDB.instantiate("XRayImporter")
	importer.texture_roots = PackedStringArray([sdk.path_join("gamedata/textures"), gamedata.path_join("textures")])
	importer.objects_root = sdk.path_join("rawdata/objects")

	var node: Node3D = null
	match args[0]:
		"object":
			var mesh: ArrayMesh = importer.load_object(args[1])
			if mesh:
				node = MeshInstance3D.new()
				node.mesh = mesh
		"scene":
			node = importer.load_scene(args[1])
		"level":
			node = importer.load_level(args[1])
	if node == null:
		printerr("échec : ", importer.get_last_error())
		quit(1)
		return
	for warning in importer.get_warnings():
		print("avertissement : ", warning)
	root.add_child(node)

	var environment := Environment.new()
	environment.background_mode = Environment.BG_COLOR
	environment.background_color = Color(0.45, 0.6, 0.8)
	environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	environment.ambient_light_color = Color(0.55, 0.55, 0.55)
	var world := WorldEnvironment.new()
	world.environment = environment
	root.add_child(world)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-50, 30, 0)
	root.add_child(sun)

	var camera := Camera3D.new()
	camera.far = 4000
	root.add_child(camera)
	var eye := args[3].split_floats(",")
	var target := args[4].split_floats(",")
	camera.look_at_from_position(Vector3(eye[0], eye[1], eye[2]), Vector3(target[0], target[1], target[2]))
	camera.current = true
	_output = args[2]


func _process(_delta: float) -> bool:
	_frames += 1
	if _frames == 30: # laisse le temps aux textures d'arriver sur la carte graphique
		root.get_texture().get_image().save_png(_output)
		print("image enregistrée : ", _output)
		quit()
	return false
