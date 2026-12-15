// Tests sur les fichiers du SDK et du jeu, que chacun extrait chez soi (ils ne sont jamais
// versionnés). Sans les variables d'environnement, les tests sont ignorés.
//
//   BOULON_SDK       dossier level_editor du SDK 0.4 (contient maps/ et rawdata/objects/)
//   BOULON_GAMEDATA  dossier gamedata extrait des archives du jeu (contient levels/)

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

#include "core/file_index.hpp"
#include "core/formats/level.hpp"
#include "core/formats/object.hpp"
#include "core/formats/scene.hpp"
#include "../unit/test_framework.hpp"

using namespace boulon;
namespace fs = std::filesystem;

namespace {

std::string env(const char *name) {
	const char *v = std::getenv(name);
	return v ? std::string(v) : std::string();
}

bool skip(const std::string &dir, const char *var) {
	if (dir.empty() || !fs::is_directory(fs::u8path(dir))) {
		std::printf("  (ignoré : %s non défini)\n", var);
		return true;
	}
	return false;
}

} // namespace

BOULON_TEST(sdk_tous_les_objets) {
	const std::string sdk = env("BOULON_SDK");
	if (skip(sdk, "BOULON_SDK")) {
		return;
	}
	size_t count = 0;
	for (const auto &e : fs::recursive_directory_iterator(fs::u8path(sdk) / "rawdata" / "objects")) {
		if (e.path().extension() != ".object") {
			continue;
		}
		++count;
		try {
			const EditableObject obj = read_object_file(e.path().u8string());
			const std::vector<MeshSurface> surfaces = build_object_surfaces(obj);
			BOULON_CHECK(!surfaces.empty());
			for (const MeshSurface &s : surfaces) {
				BOULON_CHECK(s.indices.size() % 3 == 0);
				for (uint32_t i : s.indices) {
					if (i >= s.positions.size()) {
						BOULON_CHECK(i < s.positions.size());
						break;
					}
				}
			}
		} catch (const FormatError &err) {
			std::fprintf(stderr, "  %s\n", err.what());
			BOULON_CHECK(false);
		}
	}
	std::printf("  %zu objets lus\n", count);
	BOULON_CHECK(count > 0);
}

BOULON_TEST(sdk_scenes) {
	const std::string sdk = env("BOULON_SDK");
	if (skip(sdk, "BOULON_SDK")) {
		return;
	}
	FileIndex objects({ (fs::u8path(sdk) / "rawdata" / "objects").u8string() });
	for (const auto &e : fs::directory_iterator(fs::u8path(sdk) / "maps")) {
		if (e.path().extension() != ".level") {
			continue;
		}
		const Scene scene = read_scene_file(e.path().u8string());
		std::printf("  %s : %zu objet(s), %zu lumière(s)\n", e.path().filename().u8string().c_str(),
				scene.count(SceneClass::SceneObject), scene.count(SceneClass::Light));
		BOULON_CHECK(scene.warnings.empty());
		BOULON_CHECK(scene.count(SceneClass::SceneObject) > 0);
		for (const ScenePart &p : scene.parts) {
			for (const SceneItem &i : p.items) {
				if (i.cls == SceneClass::SceneObject && objects.find(i.reference + ".object").empty()) {
					std::fprintf(stderr, "  objet introuvable : %s\n", i.reference.c_str());
					BOULON_CHECK(false);
				}
			}
		}
	}
}

BOULON_TEST(jeu_niveaux_compiles) {
	const std::string gd = env("BOULON_GAMEDATA");
	if (skip(gd, "BOULON_GAMEDATA")) {
		return;
	}
	size_t count = 0;
	for (const auto &e : fs::directory_iterator(fs::u8path(gd) / "levels")) {
		if (!fs::exists(e.path() / "level.geom")) {
			continue;
		}
		++count;
		const CompiledLevel level = read_compiled_level(e.path().u8string());
		const std::vector<MeshSurface> surfaces = build_level_surfaces(level);
		size_t triangles = 0;
		for (const MeshSurface &s : surfaces) {
			triangles += s.triangle_count();
		}
		std::printf("  %s : %zu visuels, %zu triangles\n", e.path().filename().u8string().c_str(),
				level.visuals.size(), triangles);
		BOULON_CHECK(level.warnings.empty());
		BOULON_CHECK(triangles > 0);
	}
	BOULON_CHECK(count > 0);
}

// Les arbres sont compilés avec leur matrice : elle doit être celle que nous calculons à
// partir de la scène de l'éditeur. C'est ce qui fixe la convention des angles.
BOULON_TEST(rotations_scene_contre_niveau_compile) {
	const std::string sdk = env("BOULON_SDK");
	const std::string gd = env("BOULON_GAMEDATA");
	const fs::path scene_path = fs::u8path(sdk) / "maps" / "mp_atp.level";
	const fs::path level_path = fs::u8path(gd) / "levels" / "testers_mp_atp";
	if (sdk.empty() || gd.empty() || !fs::exists(scene_path) || !fs::exists(level_path / "level")) {
		std::printf("  (ignoré : mp_atp.level et levels/testers_mp_atp nécessaires)\n");
		return;
	}
	const Scene scene = read_scene_file(scene_path.u8string());
	const CompiledLevel level = read_compiled_level(level_path.u8string());
	size_t matched = 0;
	for (const ScenePart &p : scene.parts) {
		for (const SceneItem &item : p.items) {
			if (item.cls != SceneClass::SceneObject || item.reference.rfind("trees", 0) != 0) {
				continue;
			}
			const LevelVisual *best = nullptr;
			float best_d = 1e9f;
			for (const LevelVisual &v : level.visuals) {
				if (v.has_tree_transform) {
					const Vec3 d = v.tree_transform.c - item.position;
					if (dot(d, d) < best_d) {
						best_d = dot(d, d);
						best = &v;
					}
				}
			}
			if (!best || best_d > 1e-4f) {
				continue;
			}
			++matched;
			const Transform t = item.transform();
			const Transform &c = best->tree_transform;
			const Vec3 diffs[] = { t.i - c.i, t.j - c.j, t.k - c.k };
			for (const Vec3 &d : diffs) {
				BOULON_CHECK(std::fabs(d.x) < 1e-3f && std::fabs(d.y) < 1e-3f && std::fabs(d.z) < 1e-3f);
			}
		}
	}
	std::printf("  %zu arbres comparés\n", matched);
	BOULON_CHECK(matched > 100);
}
