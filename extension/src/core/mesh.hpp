#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "core/coords.hpp"

namespace boulon {

// Un lot de triangles prêt à afficher, avec un seul matériau. C'est ce que produisent tous
// les lecteurs (objets, niveaux compilés) et ce que la partie Godot transforme en
// ArrayMesh.
struct MeshSurface {
	std::string texture; // chemin relatif au dossier textures, sans extension (ex. « trees\trees_fuflo »)
	std::string shader; // nom du shader du moteur (ex. « def_shaders\def_trans »)
	std::string material_name; // nom de la surface dans l'éditeur, s'il y en a un
	bool two_sided = false;

	std::vector<Vec3> positions;
	std::vector<Vec3> normals;
	std::vector<Vec2> uvs;
	std::vector<uint32_t> indices; // trois par triangle

	size_t triangle_count() const { return indices.size() / 3; }
};

// Passe un lot du repère X-Ray au repère Godot : positions et normales. L'ordre des
// sommets ne change pas (voir core/coords.hpp).
inline void convert_to_godot(MeshSurface &s) {
	for (Vec3 &p : s.positions) {
		p = xray_to_godot(p);
	}
	for (Vec3 &n : s.normals) {
		n = xray_to_godot(n);
	}
}

struct Aabb {
	Vec3 min{ 1e30f, 1e30f, 1e30f };
	Vec3 max{ -1e30f, -1e30f, -1e30f };

	bool valid() const { return min.x <= max.x; }
	void add(const Vec3 &p) {
		min = { p.x < min.x ? p.x : min.x, p.y < min.y ? p.y : min.y, p.z < min.z ? p.z : min.z };
		max = { p.x > max.x ? p.x : max.x, p.y > max.y ? p.y : max.y, p.z > max.z ? p.z : max.z };
	}
};

} // namespace boulon
