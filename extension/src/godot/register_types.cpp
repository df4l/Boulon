#include "godot/register_types.hpp"

#include <gdextension_interface.h>

#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>

#include "godot/boulon_api.hpp"
#include "godot/xray_importer.hpp"

using namespace godot;

void initialize_boulon_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	GDREGISTER_ABSTRACT_CLASS(boulon::BoulonAPI);
	GDREGISTER_CLASS(boulon::XRayImporter);
}

void uninitialize_boulon_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}

extern "C" {

// Point d'entrée déclaré dans boulon.gdextension (entry_symbol).
GDExtensionBool GDE_EXPORT boulon_library_init(GDExtensionInterfaceGetProcAddress p_get_proc_address,
		GDExtensionClassLibraryPtr p_library, GDExtensionInitialization *r_initialization) {
	GDExtensionBinding::InitObject init_obj(p_get_proc_address, p_library, r_initialization);

	init_obj.register_initializer(initialize_boulon_module);
	init_obj.register_terminator(uninitialize_boulon_module);
	init_obj.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);

	return init_obj.init();
}

} // extern "C"
