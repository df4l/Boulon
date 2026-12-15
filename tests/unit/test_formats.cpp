#include <cmath>

#include "core/coords.hpp"
#include "core/file_index.hpp"
#include "core/formats/level.hpp"
#include "core/formats/object.hpp"
#include "core/formats/scene.hpp"
#include "core/materials.hpp"
#include "fixtures.hpp"
#include "test_framework.hpp"

using namespace boulon;

namespace {

bool near(const Vec3 &a, const Vec3 &b, float eps = 1e-5f) {
	return std::fabs(a.x - b.x) <= eps && std::fabs(a.y - b.y) <= eps && std::fabs(a.z - b.z) <= eps;
}

} // namespace

BOULON_TEST(objet_lecture) {
	const EditableObject obj = read_object(fixtures::make_object());
	BOULON_CHECK(obj.version == 16);
	BOULON_CHECK(obj.surfaces.size() == 1);
	BOULON_CHECK(obj.meshes.size() == 1);
	if (obj.surfaces.size() != 1 || obj.meshes.size() != 1) {
		return;
	}
	const ObjectSurface &s = obj.surfaces[0];
	BOULON_CHECK(s.name == "surf" && s.texture == "Tex\\Wood" && s.game_material == "materials\\wood");
	BOULON_CHECK(s.two_sided());
	const ObjectMesh &m = obj.meshes[0];
	BOULON_CHECK(m.name == "plan");
	BOULON_CHECK(m.vertices.size() == 4 && m.faces.size() == 2);
	BOULON_CHECK(m.vmaps.size() == 1 && m.vmaps[0].size() == 4);
	BOULON_CHECK(m.surface_faces.size() == 1 && m.surface_faces[0].second.size() == 2);
}

BOULON_TEST(objet_triangles) {
	const std::vector<MeshSurface> surfaces = build_object_surfaces(read_object(fixtures::make_object()));
	BOULON_CHECK(surfaces.size() == 1);
	if (surfaces.empty()) {
		return;
	}
	const MeshSurface &s = surfaces[0];
	BOULON_CHECK(s.texture == "Tex\\Wood" && s.shader == "def_shaders\\def_vertex" && s.two_sided);
	// Quatre sommets partagés par deux triangles lissés ensemble.
	BOULON_CHECK(s.positions.size() == 4);
	BOULON_CHECK(s.indices.size() == 6);
	for (const Vec3 &n : s.normals) {
		BOULON_CHECK(near(n, { 0, 1, 0 })); // le plan regarde vers le haut
	}
	// Le sommet (0, 0, 1) porte l'UV (0, 1).
	bool found = false;
	for (size_t i = 0; i < s.positions.size(); ++i) {
		if (near(s.positions[i], { 0, 0, 1 })) {
			found = s.uvs[i] == Vec2{ 0, 1 };
		}
	}
	BOULON_CHECK(found);
}

BOULON_TEST(objet_invalide) {
	BOULON_CHECK_THROWS(read_object(fixtures::make_object(15)), FormatError);
	Bytes truncated = fixtures::make_object();
	truncated.resize(truncated.size() / 2);
	BOULON_CHECK_THROWS(read_object(truncated), FormatError);
	BOULON_CHECK_THROWS(read_object(Bytes{}), FormatError);
}

BOULON_TEST(scene_lecture) {
	fixtures::TempDir dir;
	fixtures::write_scene(dir);
	const Scene scene = read_scene_file(dir.file("test.level"));
	BOULON_CHECK(scene.version == 5);
	BOULON_CHECK(scene.name == "test");
	BOULON_CHECK(scene.camera_position == (Vec3{ 1, 2, 3 }));
	BOULON_CHECK(scene.parts.size() == 2);
	BOULON_CHECK(scene.warnings.empty());
	BOULON_CHECK(scene.count(SceneClass::SceneObject) == 1);
	BOULON_CHECK(scene.count(SceneClass::Light) == 1);

	for (const ScenePart &p : scene.parts) {
		for (const SceneItem &i : p.items) {
			if (i.cls == SceneClass::SceneObject) {
				BOULON_CHECK(i.name == "box_0000");
				BOULON_CHECK(i.reference == "props\\box");
				const Transform t = i.transform();
				BOULON_CHECK(near(t.c, { 1, 2, 3 }));
				// Un quart de tour de cap : l'axe X local part vers +Z.
				BOULON_CHECK(near(t.apply_vector({ 1, 0, 0 }), { 0, 0, 1 }));
			} else if (i.cls == SceneClass::Light) {
				BOULON_CHECK(i.light.type == 1);
				BOULON_CHECK(i.light.color[1] == 0.5f);
				BOULON_CHECK(i.light.brightness == 2.0f);
				BOULON_CHECK(i.light.range == 12.0f);
			}
		}
	}
}

BOULON_TEST(scene_absente) {
	BOULON_CHECK_THROWS(read_scene_file("/chemin/qui/n/existe/pas.level"), FormatError);
}

BOULON_TEST(niveau_lecture) {
	const CompiledLevel level = read_compiled_level(fixtures::make_level(), fixtures::make_geom());
	BOULON_CHECK(level.xrlc_version == 14);
	BOULON_CHECK(level.shaders.size() == 2);
	BOULON_CHECK(level.shaders[1].shader == "def_shaders\\def_vertex");
	BOULON_CHECK(level.shaders[1].textures.size() == 3 && level.shaders[1].textures[0] == "tex\\wood");
	BOULON_CHECK(level.visuals.size() == 3);
	BOULON_CHECK(level.vertex_buffers.size() == 2 && level.index_buffers.size() == 1);
	BOULON_CHECK(level.vertex_buffers[0].stride == 32);
	BOULON_CHECK(level.visuals[1].lods.size() == 1);
	BOULON_CHECK(level.visuals[2].has_tree_transform);
	BOULON_CHECK(level.warnings.empty());
}

BOULON_TEST(niveau_triangles) {
	const CompiledLevel level = read_compiled_level(fixtures::make_level(), fixtures::make_geom());
	const std::vector<MeshSurface> surfaces = build_level_surfaces(level);
	BOULON_CHECK(surfaces.size() == 1); // trois visuels, un seul shader
	if (surfaces.empty()) {
		return;
	}
	const MeshSurface &s = surfaces[0];
	BOULON_CHECK(s.texture == "tex\\wood");
	BOULON_CHECK(s.positions.size() == 9 && s.indices.size() == 9);
	BOULON_CHECK(near(s.normals[0], { 0, 1, 0 }, 0.01f));
	// UV statiques : (1024 + 128/255) × 32/32768 et 2048 × 32/32768.
	BOULON_CHECK_NEAR(s.uvs[0].x, (1024.0 + 128.0 / 255.0) / 1024.0, 1e-6);
	BOULON_CHECK_NEAR(s.uvs[0].y, 2.0, 1e-6);
	// L'arbre : déplacé par sa matrice, UV sur 2048.
	BOULON_CHECK(near(s.positions[6], { 10, 0, 0 }));
	BOULON_CHECK_NEAR(s.uvs[6].x, 1.0, 1e-6);
	BOULON_CHECK_NEAR(s.uvs[6].y, 0.5, 1e-6);
}

BOULON_TEST(niveau_invalide) {
	Bytes level = fixtures::make_level();
	level[8] = 13; // version xrLC
	BOULON_CHECK_THROWS(read_compiled_level(level, fixtures::make_geom()), FormatError);
	BOULON_CHECK_THROWS(read_compiled_level(fixtures::make_level(), Bytes{}), FormatError);
}

BOULON_TEST(conversion_des_transformations) {
	// Transformer puis convertir, ou convertir puis appliquer la transformation convertie :
	// même résultat.
	const Transform t = object_transform({ 4, -2, 7 }, { 0.3f, -1.2f, 0.7f }, { 1, 2, 0.5f });
	const Transform g = xray_to_godot(t);
	for (const Vec3 &p : { Vec3{ 1, 0, 0 }, Vec3{ 0, 1, 0 }, Vec3{ 0.5f, -3, 2 } }) {
		BOULON_CHECK(near(xray_to_godot(t.apply(p)), g.apply(xray_to_godot(p)), 1e-4f));
	}
}

BOULON_TEST(rotation_orthonormee) {
	const Transform r = rotation_hpb(0.4f, -0.9f, 2.1f);
	BOULON_CHECK_NEAR(dot(r.i, r.i), 1.0, 1e-5);
	BOULON_CHECK_NEAR(dot(r.i, r.j), 0.0, 1e-5);
	BOULON_CHECK_NEAR(dot(r.j, r.k), 0.0, 1e-5);
	// Repère direct dans la convention d'X-Ray : i × j = k.
	BOULON_CHECK(near(cross(r.i, r.j), r.k, 1e-5f));
}

BOULON_TEST(index_de_fichiers_sans_casse) {
	fixtures::TempDir dir;
	Writer w;
	w.u8(1);
	fixtures::write(dir.file("Trees/Trees_Bark.DDS"), w);
	FileIndex index({ dir.file("absent"), dir.path.u8string() });
	BOULON_CHECK(!index.find("trees\\trees_bark.dds").empty());
	BOULON_CHECK(!index.find("TREES/TREES_BARK.dds").empty());
	BOULON_CHECK(index.find("trees\\autre.dds").empty());
	BOULON_CHECK(FileIndex::normalize("\\A\\\\b/C") == "a/b/c");
}

BOULON_TEST(alpha_des_shaders) {
	BOULON_CHECK(guess_alpha_mode("def_shaders\\def_vertex") == AlphaMode::Opaque);
	BOULON_CHECK(guess_alpha_mode("def_shaders\\def_aref") == AlphaMode::Test);
	BOULON_CHECK(guess_alpha_mode("flora\\leaf_wave") == AlphaMode::Test);
	BOULON_CHECK(guess_alpha_mode("levels\\mp_atp_grass") == AlphaMode::Opaque);
	BOULON_CHECK(guess_alpha_mode("effects\\glow") == AlphaMode::Blend);
}
