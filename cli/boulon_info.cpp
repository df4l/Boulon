// boulon-info : lit un fichier X-Ray avec les lecteurs de Boulon et en affiche un résumé.
// Sert à vérifier les lecteurs sur de vrais fichiers.
//
//   boulon-info object <fichier.object>
//   boulon-info scene  <fichier.level>
//   boulon-info level  <dossier du niveau compilé>

#include <cstdio>
#include <cstring>
#include <map>
#include <string>

#include "core/formats/level.hpp"
#include "core/formats/object.hpp"
#include "core/formats/scene.hpp"

using namespace boulon;

namespace {

void print_surfaces(const std::vector<MeshSurface> &surfaces) {
	size_t vertices = 0;
	size_t triangles = 0;
	Aabb box;
	for (const MeshSurface &s : surfaces) {
		vertices += s.positions.size();
		triangles += s.triangle_count();
		for (const Vec3 &p : s.positions) {
			box.add(p);
		}
	}
	std::printf("lots : %zu, sommets : %zu, triangles : %zu\n", surfaces.size(), vertices, triangles);
	if (box.valid()) {
		std::printf("boîte : (%.2f %.2f %.2f) – (%.2f %.2f %.2f)\n", box.min.x, box.min.y, box.min.z, box.max.x,
				box.max.y, box.max.z);
	}
}

int info_object(const char *path) {
	const EditableObject obj = read_object_file(path);
	std::printf("version %u, %zu maillage(s), %zu surface(s)%s\n", obj.version, obj.meshes.size(),
			obj.surfaces.size(), obj.has_skeleton ? ", squelette" : "");
	for (const ObjectSurface &s : obj.surfaces) {
		std::printf("  surface %-24s texture %-36s shader %s%s\n", s.name.c_str(), s.texture.c_str(),
				s.engine_shader.c_str(), s.two_sided() ? " (deux côtés)" : "");
	}
	for (const ObjectMesh &m : obj.meshes) {
		std::printf("  maillage %-20s %zu sommets, %zu faces, %zu carte(s)\n", m.name.c_str(), m.vertices.size(),
				m.faces.size(), m.vmaps.size());
	}
	print_surfaces(build_object_surfaces(obj));
	return 0;
}

int info_scene(const char *path) {
	const Scene scene = read_scene_file(path);
	std::printf("scène « %s », version %u, %zu fichier(s) .part\n", scene.name.c_str(), scene.version,
			scene.parts.size());
	std::map<std::string, size_t> counts;
	for (const ScenePart &p : scene.parts) {
		std::printf("  %-22s %-14s %zu élément(s)\n", p.file_name.c_str(), scene_class_name(p.cls), p.items.size());
	}
	size_t shown = 0;
	for (const ScenePart &p : scene.parts) {
		for (const SceneItem &i : p.items) {
			if (i.cls == SceneClass::SceneObject && shown < 5) {
				++shown;
				std::printf("    %s -> %s pos (%.2f %.2f %.2f) rot (%.3f %.3f %.3f) éch. (%.2f %.2f %.2f)\n",
						i.name.c_str(), i.reference.c_str(), i.position.x, i.position.y, i.position.z, i.rotation.x,
						i.rotation.y, i.rotation.z, i.scale.x, i.scale.y, i.scale.z);
			}
		}
	}
	for (const std::string &w : scene.warnings) {
		std::printf("  avertissement : %s\n", w.c_str());
	}
	return 0;
}

int info_level(const char *path) {
	const CompiledLevel level = read_compiled_level(path);
	std::printf("xrLC %u, qualité %u, %zu shaders, %zu visuels, %zu VB, %zu IB, %zu SWI\n", level.xrlc_version,
			level.xrlc_quality, level.shaders.size(), level.visuals.size(), level.vertex_buffers.size(),
			level.index_buffers.size(), level.swis.size());
	std::map<int, size_t> types;
	for (const LevelVisual &v : level.visuals) {
		++types[v.type];
	}
	for (const auto &[type, count] : types) {
		std::printf("  visuels de type %d : %zu\n", type, count);
	}
	for (const std::string &w : level.warnings) {
		std::printf("  avertissement : %s\n", w.c_str());
	}
	print_surfaces(build_level_surfaces(level));
	return 0;
}

} // namespace

int main(int argc, char **argv) {
	if (argc != 3) {
		std::fprintf(stderr, "usage : boulon-info object|scene|level <chemin>\n");
		return 2;
	}
	try {
		if (std::strcmp(argv[1], "object") == 0) {
			return info_object(argv[2]);
		}
		if (std::strcmp(argv[1], "scene") == 0) {
			return info_scene(argv[2]);
		}
		if (std::strcmp(argv[1], "level") == 0) {
			return info_level(argv[2]);
		}
	} catch (const FormatError &e) {
		std::fprintf(stderr, "erreur : %s\n", e.what());
		return 1;
	}
	std::fprintf(stderr, "type inconnu : %s\n", argv[1]);
	return 2;
}
