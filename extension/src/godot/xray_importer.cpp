#include "godot/xray_importer.hpp"

#include <cmath>

#include <godot_cpp/classes/directional_light3d.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/marker3d.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/omni_light3d.hpp>
#include <godot_cpp/classes/spot_light3d.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>

#include "core/coords.hpp"
#include "core/formats/level.hpp"
#include "core/formats/object.hpp"
#include "core/formats/scene.hpp"
#include "core/materials.hpp"

using namespace godot;

namespace boulon {

namespace {

constexpr int32_t kMaxSurfaces = 256; // limite d'un ArrayMesh dans Godot

std::string to_std(const String &s) {
	const CharString utf8 = s.utf8();
	return std::string(utf8.get_data(), static_cast<size_t>(utf8.length()));
}

String to_godot(const std::string &s) {
	return String::utf8(s.c_str(), static_cast<int64_t>(s.size()));
}

// Littéral UTF-8 (godot-cpp lirait un const char * comme du Latin-1).
String u8(const char *s) {
	return String::utf8(s);
}

Vector3 to_godot(const Vec3 &v) {
	return Vector3(v.x, v.y, v.z);
}

// Transformation X-Ray vers Transform3D Godot (la conversion de repère est faite par
// core/coords.hpp).
Transform3D to_godot(const Transform &xray) {
	const Transform t = xray_to_godot(xray);
	return Transform3D(Basis(to_godot(t.i), to_godot(t.j), to_godot(t.k)), to_godot(t.c));
}

// Les noms de nœuds Godot n'acceptent pas certains caractères.
String node_name(const std::string &name, const char *fallback) {
	String s = to_godot(name.empty() ? std::string(fallback) : name);
	static const char *forbidden[] = { ".", ":", "@", "/", "\"", "%", "\\" };
	for (const char *c : forbidden) {
		s = s.replace(c, "_");
	}
	return s;
}

Node3D *group_node(Node3D *parent, const String &name) {
	Node3D *n = memnew(Node3D);
	n->set_name(name);
	parent->add_child(n);
	return n;
}

} // namespace

void XRayImporter::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_texture_roots", "roots"), &XRayImporter::set_texture_roots);
	ClassDB::bind_method(D_METHOD("get_texture_roots"), &XRayImporter::get_texture_roots);
	ClassDB::bind_method(D_METHOD("set_objects_root", "root"), &XRayImporter::set_objects_root);
	ClassDB::bind_method(D_METHOD("get_objects_root"), &XRayImporter::get_objects_root);
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_STRING_ARRAY, "texture_roots"), "set_texture_roots", "get_texture_roots");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "objects_root"), "set_objects_root", "get_objects_root");

	ClassDB::bind_method(D_METHOD("load_object", "path"), &XRayImporter::load_object);
	ClassDB::bind_method(D_METHOD("load_scene", "level_path"), &XRayImporter::load_scene);
	ClassDB::bind_method(D_METHOD("load_level", "level_dir"), &XRayImporter::load_level);
	ClassDB::bind_method(D_METHOD("get_last_error"), &XRayImporter::get_last_error);
	ClassDB::bind_method(D_METHOD("get_warnings"), &XRayImporter::get_warnings);
	ClassDB::bind_method(D_METHOD("clear_cache"), &XRayImporter::clear_cache);
}

void XRayImporter::set_texture_roots(const PackedStringArray &p_roots) {
	texture_roots_ = p_roots;
	std::vector<std::string> roots;
	for (int64_t i = 0; i < p_roots.size(); ++i) {
		roots.push_back(to_std(p_roots[i]));
	}
	textures_.set_roots(std::move(roots));
	texture_cache_.clear();
	material_cache_.clear();
	object_cache_.clear();
}

PackedStringArray XRayImporter::get_texture_roots() const {
	return texture_roots_;
}

void XRayImporter::set_objects_root(const String &p_root) {
	objects_root_ = p_root;
	objects_.set_roots({ to_std(p_root) });
	object_cache_.clear();
}

String XRayImporter::get_objects_root() const {
	return objects_root_;
}

String XRayImporter::get_last_error() const {
	return last_error_;
}

PackedStringArray XRayImporter::get_warnings() const {
	return warnings_;
}

void XRayImporter::clear_cache() {
	texture_cache_.clear();
	material_cache_.clear();
	object_cache_.clear();
	textures_.set_roots(textures_.roots());
	objects_.set_roots(objects_.roots());
}

void XRayImporter::begin() {
	last_error_ = String();
	warnings_.clear();
}

void XRayImporter::warn(const String &p_message) {
	// Pas de doublons : une texture absente utilisée cent fois n'est signalée qu'une fois.
	if (!warnings_.has(p_message)) {
		warnings_.push_back(p_message);
	}
}

Ref<Texture2D> XRayImporter::texture(const std::string &p_name, bool p_alpha) {
	if (p_name.empty()) {
		return Ref<Texture2D>();
	}
	const std::string key = FileIndex::normalize(p_name) + (p_alpha ? "|a" : "");
	auto it = texture_cache_.find(key);
	if (it != texture_cache_.end()) {
		return it->second;
	}

	Ref<Texture2D> result;
	const std::string path = textures_.find(p_name + ".dds");
	if (path.empty()) {
		warn(u8("texture introuvable : ") + to_godot(p_name));
	} else {
		const PackedByteArray bytes = FileAccess::get_file_as_bytes(to_godot(path));
		Ref<Image> image;
		image.instantiate();
		if (bytes.is_empty() || image->load_dds_from_buffer(bytes) != OK) {
			warn(u8("texture illisible : ") + to_godot(path));
		} else {
			// Godot affiche le DXT1 sans son alpha d'un bit : quand l'alpha compte, on le
			// décompresse (au prix de plus de mémoire vidéo).
			if (p_alpha && image->get_format() == Image::FORMAT_DXT1) {
				image->decompress();
				if (!image->has_mipmaps()) {
					image->generate_mipmaps();
				}
			}
			result = ImageTexture::create_from_image(image);
		}
	}
	texture_cache_.emplace(key, result);
	return result;
}

Ref<Material> XRayImporter::material(const MeshSurface &p_surface) {
	const AlphaMode alpha = guess_alpha_mode(p_surface.shader);
	const std::string key = FileIndex::normalize(p_surface.texture) + "|" + std::to_string(static_cast<int>(alpha)) +
			(p_surface.two_sided ? "|2" : "|1");
	auto it = material_cache_.find(key);
	if (it != material_cache_.end()) {
		return it->second;
	}

	Ref<StandardMaterial3D> m;
	m.instantiate();
	m->set_name(to_godot(p_surface.texture.empty() ? p_surface.material_name : p_surface.texture));
	const Ref<Texture2D> tex = texture(p_surface.texture, alpha != AlphaMode::Opaque);
	if (tex.is_valid()) {
		m->set_texture(BaseMaterial3D::TEXTURE_ALBEDO, tex);
	} else {
		m->set_albedo(Color(0.6, 0.6, 0.6)); // gris neutre : texture absente
	}
	switch (alpha) {
		case AlphaMode::Test:
			m->set_transparency(BaseMaterial3D::TRANSPARENCY_ALPHA_SCISSOR);
			m->set_alpha_scissor_threshold(0.5);
			break;
		case AlphaMode::Blend:
			m->set_transparency(BaseMaterial3D::TRANSPARENCY_ALPHA);
			break;
		case AlphaMode::Opaque:
			break;
	}
	if (p_surface.two_sided) {
		m->set_cull_mode(BaseMaterial3D::CULL_DISABLED);
	}
	m->set_meta("xray_shader", to_godot(p_surface.shader));
	m->set_meta("xray_texture", to_godot(p_surface.texture));
	material_cache_.emplace(key, m);
	return m;
}

void XRayImporter::add_surfaces(const Ref<ArrayMesh> &p_mesh, const std::vector<MeshSurface> &p_surfaces) {
	for (const MeshSurface &s : p_surfaces) {
		if (s.indices.empty()) {
			continue;
		}
		if (p_mesh->get_surface_count() >= kMaxSurfaces) {
			warn(u8("trop de surfaces dans un maillage, les suivantes sont ignorées"));
			break;
		}
		PackedVector3Array positions;
		PackedVector3Array normals;
		PackedVector2Array uvs;
		PackedInt32Array indices;
		positions.resize(static_cast<int64_t>(s.positions.size()));
		normals.resize(static_cast<int64_t>(s.normals.size()));
		uvs.resize(static_cast<int64_t>(s.uvs.size()));
		indices.resize(static_cast<int64_t>(s.indices.size()));
		for (size_t i = 0; i < s.positions.size(); ++i) {
			positions.set(static_cast<int64_t>(i), to_godot(s.positions[i]));
		}
		for (size_t i = 0; i < s.normals.size(); ++i) {
			normals.set(static_cast<int64_t>(i), to_godot(s.normals[i]));
		}
		for (size_t i = 0; i < s.uvs.size(); ++i) {
			uvs.set(static_cast<int64_t>(i), Vector2(s.uvs[i].x, s.uvs[i].y));
		}
		for (size_t i = 0; i < s.indices.size(); ++i) {
			indices.set(static_cast<int64_t>(i), static_cast<int32_t>(s.indices[i]));
		}

		Array arrays;
		arrays.resize(Mesh::ARRAY_MAX);
		arrays[Mesh::ARRAY_VERTEX] = positions;
		arrays[Mesh::ARRAY_NORMAL] = normals;
		arrays[Mesh::ARRAY_TEX_UV] = uvs;
		arrays[Mesh::ARRAY_INDEX] = indices;
		p_mesh->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, arrays);
		const int32_t index = p_mesh->get_surface_count() - 1;
		p_mesh->surface_set_material(index, material(s));
		p_mesh->surface_set_name(index, to_godot(s.material_name.empty() ? s.texture : s.material_name));
	}
}

Ref<ArrayMesh> XRayImporter::object_mesh(const std::string &p_path) {
	auto it = object_cache_.find(p_path);
	if (it != object_cache_.end()) {
		return it->second;
	}
	EditableObject obj = read_object_file(p_path); // lève FormatError
	std::vector<MeshSurface> surfaces = build_object_surfaces(obj);
	for (MeshSurface &s : surfaces) {
		convert_to_godot(s);
	}
	Ref<ArrayMesh> mesh;
	mesh.instantiate();
	add_surfaces(mesh, surfaces);
	if (obj.has_skeleton) {
		warn(u8("squelette ignoré (objet affiché dans sa pose de repos) : ") + to_godot(p_path));
	}
	object_cache_.emplace(p_path, mesh);
	return mesh;
}

Ref<ArrayMesh> XRayImporter::load_object(const String &p_path) {
	begin();
	try {
		return object_mesh(to_std(p_path));
	} catch (const FormatError &e) {
		last_error_ = to_godot(e.what());
	} catch (const std::exception &e) {
		last_error_ = u8("erreur inattendue : ") + to_godot(e.what());
	}
	return Ref<ArrayMesh>();
}

Node3D *XRayImporter::load_scene(const String &p_level_path) {
	begin();
	Scene scene;
	try {
		scene = read_scene_file(to_std(p_level_path));
	} catch (const FormatError &e) {
		last_error_ = to_godot(e.what());
		return nullptr;
	} catch (const std::exception &e) {
		last_error_ = u8("erreur inattendue : ") + to_godot(e.what());
		return nullptr;
	}
	for (const std::string &w : scene.warnings) {
		warn(to_godot(w));
	}

	Node3D *root = memnew(Node3D);
	root->set_name(node_name(scene.name, "scene"));
	root->set_meta("xray_kind", "scene");
	root->set_meta("xray_path", p_level_path);

	for (const ScenePart &part : scene.parts) {
		if (part.items.empty()) {
			continue;
		}
		Node3D *folder = group_node(root, scene_class_name(part.cls));
		for (const SceneItem &item : part.items) {
			Node3D *node = nullptr;
			switch (item.cls) {
				case SceneClass::SceneObject: {
					const std::string path = objects_.find(item.reference + ".object");
					Ref<ArrayMesh> mesh;
					if (path.empty()) {
						warn(u8("objet introuvable : ") + to_godot(item.reference));
					} else {
						try {
							mesh = object_mesh(path);
						} catch (const FormatError &e) {
							warn(to_godot(e.what()));
						}
					}
					if (mesh.is_valid()) {
						MeshInstance3D *mi = memnew(MeshInstance3D);
						mi->set_mesh(mesh);
						node = mi;
					} else {
						node = memnew(Marker3D);
					}
					node->set_meta("xray_reference", to_godot(item.reference));
					break;
				}
				case SceneClass::Light: {
					const SceneLight &l = item.light;
					const Color color(l.color[0], l.color[1], l.color[2]);
					if (l.type == 2) {
						SpotLight3D *spot = memnew(SpotLight3D);
						spot->set_param(Light3D::PARAM_RANGE, l.range);
						// Le moteur donne l'ouverture totale du cône ; Godot attend la moitié.
						spot->set_param(Light3D::PARAM_SPOT_ANGLE, std::fmin(89.0, l.cone * 90.0 / 3.14159265358979323846));
						node = spot;
					} else if (l.type == 3) {
						node = memnew(DirectionalLight3D);
					} else {
						OmniLight3D *omni = memnew(OmniLight3D);
						omni->set_param(Light3D::PARAM_RANGE, l.range);
						node = omni;
					}
					Light3D *light = static_cast<Light3D *>(node);
					light->set_color(color);
					light->set_param(Light3D::PARAM_ENERGY, l.brightness);
					break;
				}
				case SceneClass::Glow:
					node = memnew(Marker3D);
					node->set_meta("xray_texture", to_godot(item.glow.texture));
					node->set_meta("xray_shader", to_godot(item.glow.shader));
					node->set_meta("xray_radius", item.glow.radius);
					break;
				case SceneClass::Group: {
					node = memnew(Node3D);
					PackedStringArray members;
					for (const std::string &m : item.members) {
						members.push_back(to_godot(m));
					}
					node->set_meta("xray_members", members);
					break;
				}
				default:
					node = memnew(Marker3D);
					break;
			}
			node->set_name(node_name(item.name, scene_class_name(item.cls)));
			node->set_transform(to_godot(item.transform()));
			node->set_meta("xray_class", scene_class_name(item.cls));
			folder->add_child(node, true);
		}
	}
	return root;
}

Node3D *XRayImporter::load_level(const String &p_level_dir) {
	begin();
	std::vector<MeshSurface> surfaces;
	try {
		const CompiledLevel level = read_compiled_level(to_std(p_level_dir));
		for (const std::string &w : level.warnings) {
			warn(to_godot(w));
		}
		surfaces = build_level_surfaces(level);
	} catch (const FormatError &e) {
		last_error_ = to_godot(e.what());
		return nullptr;
	} catch (const std::exception &e) {
		last_error_ = u8("erreur inattendue : ") + to_godot(e.what());
		return nullptr;
	}

	Node3D *root = memnew(Node3D);
	String name = p_level_dir.replace("\\", "/").trim_suffix("/").get_file();
	root->set_name(node_name(to_std(name), "level"));
	root->set_meta("xray_kind", "level");
	root->set_meta("xray_path", p_level_dir);

	// Un nœud par shader : un ArrayMesh ne peut pas dépasser 256 surfaces, et un niveau
	// utilise plusieurs centaines de shaders.
	for (MeshSurface &s : surfaces) {
		convert_to_godot(s);
		Ref<ArrayMesh> mesh;
		mesh.instantiate();
		add_surfaces(mesh, { s });
		MeshInstance3D *mi = memnew(MeshInstance3D);
		mi->set_mesh(mesh);
		mi->set_name(node_name(s.texture, "surface"));
		mi->set_meta("xray_shader", to_godot(s.shader));
		root->add_child(mi, true);
	}
	return root;
}

} // namespace boulon
