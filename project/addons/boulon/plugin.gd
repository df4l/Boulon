@tool
extends EditorPlugin
## Ajoute au menu Projet > Outils l'ouverture des fichiers X-Ray dans la scène éditée, et
## l'import des .object placés dans le projet.

const MENU_SCENE := "Boulon : ouvrir une scène de l'éditeur X-Ray (.level)…"
const MENU_LEVEL := "Boulon : ouvrir un niveau compilé…"
const MENU_OBJECT := "Boulon : ajouter un objet X-Ray (.object)…"

var _import_plugin: EditorImportPlugin
var _dialog: EditorFileDialog
var _mode := ""


func _enter_tree() -> void:
	BoulonSettings.register()
	_import_plugin = preload("object_import_plugin.gd").new()
	add_import_plugin(_import_plugin)

	_dialog = EditorFileDialog.new()
	_dialog.access = EditorFileDialog.ACCESS_FILESYSTEM
	_dialog.file_selected.connect(_on_path_selected)
	_dialog.dir_selected.connect(_on_path_selected)
	EditorInterface.get_base_control().add_child(_dialog)

	add_tool_menu_item(MENU_SCENE, _ask.bind("scene"))
	add_tool_menu_item(MENU_LEVEL, _ask.bind("level"))
	add_tool_menu_item(MENU_OBJECT, _ask.bind("object"))


func _exit_tree() -> void:
	remove_tool_menu_item(MENU_SCENE)
	remove_tool_menu_item(MENU_LEVEL)
	remove_tool_menu_item(MENU_OBJECT)
	remove_import_plugin(_import_plugin)
	_import_plugin = null
	_dialog.queue_free()
	_dialog = null


func _ask(mode: String) -> void:
	_mode = mode
	_dialog.clear_filters()
	match mode:
		"scene":
			_dialog.file_mode = EditorFileDialog.FILE_MODE_OPEN_FILE
			_dialog.title = "Scène de l'éditeur X-Ray"
			_dialog.add_filter("*.level", "Scène X-Ray")
		"level":
			_dialog.file_mode = EditorFileDialog.FILE_MODE_OPEN_DIR
			_dialog.title = "Dossier d'un niveau compilé (level, level.geom)"
		"object":
			_dialog.file_mode = EditorFileDialog.FILE_MODE_OPEN_FILE
			_dialog.title = "Objet X-Ray"
			_dialog.add_filter("*.object", "Objet X-Ray")
	_dialog.popup_file_dialog()


func _on_path_selected(path: String) -> void:
	var root := EditorInterface.get_edited_scene_root()
	if root == null:
		push_error("Boulon : ouvrez ou créez d'abord une scène 3D, le résultat y sera ajouté.")
		return
	var importer := BoulonSettings.make_importer()
	if importer == null:
		return

	var node: Node3D = null
	match _mode:
		"scene":
			node = importer.load_scene(path)
		"level":
			node = importer.load_level(path)
		"object":
			var mesh: ArrayMesh = importer.load_object(path)
			if mesh:
				var instance := MeshInstance3D.new()
				instance.mesh = mesh
				instance.name = path.get_file().get_basename()
				node = instance
	if node == null:
		push_error("Boulon : " + importer.get_last_error())
		return
	BoulonSettings.report_warnings(importer)

	var undo := get_undo_redo()
	undo.create_action("Boulon : ajouter " + path.get_file())
	undo.add_do_method(root, "add_child", node, true)
	undo.add_do_method(self, "_take_ownership", node, root)
	undo.add_do_reference(node)
	undo.add_undo_method(root, "remove_child", node)
	undo.commit_action()
	EditorInterface.edit_node(node)


# Les nœuds ajoutés doivent appartenir à la scène pour être enregistrés avec elle.
func _take_ownership(node: Node, owner: Node) -> void:
	node.owner = owner
	for child in node.get_children():
		_take_ownership(child, owner)
