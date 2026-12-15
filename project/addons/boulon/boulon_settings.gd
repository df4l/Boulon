@tool
class_name BoulonSettings
extends RefCounted
## Réglages de Boulon, propres à chaque machine : ils vivent dans les paramètres de
## l'éditeur (Éditeur > Paramètres de l'éditeur > Boulon), pas dans le projet.

## Dossiers où chercher les textures (.dds), dans l'ordre : par exemple le gamedata/textures
## du SDK, puis celui extrait des archives du jeu.
const TEXTURES := "boulon/chemins/textures"
## Dossier rawdata/objects du SDK : les scènes y cherchent leurs objets.
const OBJECTS := "boulon/chemins/objets"


static func register() -> void:
	var settings := EditorInterface.get_editor_settings()
	if not settings.has_setting(TEXTURES):
		settings.set_setting(TEXTURES, PackedStringArray())
	settings.set_initial_value(TEXTURES, PackedStringArray(), false)
	settings.add_property_info({
		"name": TEXTURES,
		"type": TYPE_PACKED_STRING_ARRAY,
		"hint": PROPERTY_HINT_TYPE_STRING,
		"hint_string": "%d/%d:" % [TYPE_STRING, PROPERTY_HINT_GLOBAL_DIR],
	})
	if not settings.has_setting(OBJECTS):
		settings.set_setting(OBJECTS, "")
	settings.set_initial_value(OBJECTS, "", false)
	settings.add_property_info({
		"name": OBJECTS,
		"type": TYPE_STRING,
		"hint": PROPERTY_HINT_GLOBAL_DIR,
	})


## Un importeur configuré avec les réglages, ou null si l'extension n'est pas chargée.
static func make_importer() -> RefCounted:
	if not ClassDB.class_exists("XRayImporter"):
		push_error("Boulon : l'extension n'est pas chargée (bibliothèque absente de addons/boulon/bin ?).")
		return null
	var importer: RefCounted = ClassDB.instantiate("XRayImporter")
	var settings := EditorInterface.get_editor_settings()
	if settings.has_setting(TEXTURES):
		importer.texture_roots = settings.get_setting(TEXTURES)
	if settings.has_setting(OBJECTS):
		importer.objects_root = settings.get_setting(OBJECTS)
	return importer


## Affiche les avertissements de l'importeur dans la sortie de l'éditeur.
static func report_warnings(importer: RefCounted) -> void:
	for warning in importer.get_warnings():
		push_warning("Boulon : " + warning)
