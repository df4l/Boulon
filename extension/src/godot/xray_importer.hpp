#pragma once

#include <map>
#include <string>

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>

#include "core/file_index.hpp"
#include "core/mesh.hpp"

namespace boulon {

// Charge les fichiers X-Ray dans Godot : objets (.object) en ArrayMesh, scènes de
// l'éditeur (.level) et niveaux compilés en arbres de nœuds.
//
//   var imp := XRayImporter.new()
//   imp.texture_roots = ["/chemin/gamedata/textures"]
//   imp.objects_root = "/chemin/rawdata/objects"
//   var mesh := imp.load_object("/chemin/arbre.object")
//   var scene := imp.load_scene("/chemin/maps/mp_atp.level")
//   var level := imp.load_level("/chemin/gamedata/levels/l01_escape")
//
// En cas d'échec, les méthodes renvoient null et get_last_error() explique pourquoi. Les
// problèmes non bloquants (texture ou objet introuvable…) sont dans get_warnings().
//
// Les textures, matériaux et objets déjà chargés sont gardés en cache par l'importeur :
// réutiliser le même importeur pour plusieurs chargements évite de les relire.
class XRayImporter : public godot::RefCounted {
	GDCLASS(XRayImporter, godot::RefCounted)

protected:
	static void _bind_methods();

public:
	void set_texture_roots(const godot::PackedStringArray &p_roots);
	godot::PackedStringArray get_texture_roots() const;
	void set_objects_root(const godot::String &p_root);
	godot::String get_objects_root() const;

	godot::Ref<godot::ArrayMesh> load_object(const godot::String &p_path);
	godot::Node3D *load_scene(const godot::String &p_level_path);
	godot::Node3D *load_level(const godot::String &p_level_dir);

	godot::String get_last_error() const;
	godot::PackedStringArray get_warnings() const;
	void clear_cache();

private:
	void begin();
	void warn(const godot::String &p_message);
	// p_alpha : la texture doit garder son canal alpha (découpe ou mélange).
	godot::Ref<godot::Texture2D> texture(const std::string &p_name, bool p_alpha);
	godot::Ref<godot::Material> material(const MeshSurface &p_surface);
	// Ajoute les lots à un ArrayMesh (déjà convertis vers le repère de Godot).
	void add_surfaces(const godot::Ref<godot::ArrayMesh> &p_mesh, const std::vector<MeshSurface> &p_surfaces);
	godot::Ref<godot::ArrayMesh> object_mesh(const std::string &p_path);

	godot::PackedStringArray texture_roots_;
	godot::String objects_root_;
	FileIndex textures_;
	FileIndex objects_;

	godot::String last_error_;
	godot::PackedStringArray warnings_;

	std::map<std::string, godot::Ref<godot::Texture2D>> texture_cache_;
	std::map<std::string, godot::Ref<godot::Material>> material_cache_;
	std::map<std::string, godot::Ref<godot::ArrayMesh>> object_cache_;
};

} // namespace boulon
