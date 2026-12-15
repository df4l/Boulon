@tool
extends EditorImportPlugin
## Importe les .object placés dans le projet en ArrayMesh (un .mesh dans .godot/imported).
## Les textures sont cherchées dans les dossiers réglés dans les paramètres de l'éditeur.


func _get_importer_name() -> String:
	return "boulon.xray_object"


func _get_visible_name() -> String:
	return "Objet X-Ray"


func _get_recognized_extensions() -> PackedStringArray:
	return PackedStringArray(["object"])


func _get_save_extension() -> String:
	return "mesh"


func _get_resource_type() -> String:
	return "ArrayMesh"


func _get_preset_count() -> int:
	return 1


func _get_preset_name(_preset_index: int) -> String:
	return "Par défaut"


func _get_import_options(_path: String, _preset_index: int) -> Array[Dictionary]:
	return []


func _get_option_visibility(_path: String, _option_name: StringName, _options: Dictionary) -> bool:
	return true


func _get_priority() -> float:
	return 1.0


func _get_import_order() -> int:
	return 0


func _import(source_file: String, save_path: String, _options: Dictionary,
		_platform_variants: Array[String], _gen_files: Array[String]) -> Error:
	var importer := BoulonSettings.make_importer()
	if importer == null:
		return ERR_UNAVAILABLE
	var mesh: ArrayMesh = importer.load_object(ProjectSettings.globalize_path(source_file))
	if mesh == null:
		push_error("Boulon : %s : %s" % [source_file, importer.get_last_error()])
		return ERR_PARSE_ERROR
	BoulonSettings.report_warnings(importer)
	return ResourceSaver.save(mesh, "%s.%s" % [save_path, _get_save_extension()])
