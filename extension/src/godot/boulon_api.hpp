#pragma once

#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/vector3.hpp>

namespace boulon {

// Fonctions utilitaires de Boulon exposées à GDScript, sous forme de méthodes statiques :
//   BoulonAPI.get_version()
//   BoulonAPI.xray_to_godot(Vector3(1, 2, 3))
class BoulonAPI : public godot::Object {
	GDCLASS(BoulonAPI, godot::Object)

protected:
	static void _bind_methods();

public:
	static godot::String get_version();
	static godot::Vector3 xray_to_godot(const godot::Vector3 &p_position);
	static godot::Vector3 godot_to_xray(const godot::Vector3 &p_position);
};

} // namespace boulon
