#pragma once

#include <string>
#include <vector>

#include "core/io/reader.hpp"
#include "core/mesh.hpp"

namespace boulon {

// Un objet de l'éditeur (fichier .object, « editable object »). Voir docs/formats/object.md.
// Les coordonnées restent dans le repère d'X-Ray.

struct ObjectSurface {
	std::string name;
	std::string engine_shader; // ex. def_shaders\def_vertex
	std::string compiler_shader; // ex. default
	std::string game_material; // ex. materials\wood
	std::string texture; // ex. trees\trees_bark_a_02
	std::string vmap; // nom de la carte UV, en général « Texture »
	uint32_t flags = 0; // bit 0 : faces visibles des deux côtés
	uint32_t fvf = 0;
	uint32_t tc_count = 0;

	bool two_sided() const { return (flags & 1u) != 0; }
};

struct ObjectFace {
	uint32_t vertex[3] = {};
	uint32_t vmref[3] = {}; // index dans ObjectMesh::vmrefs
};

// Une référence d'un coin de face vers une valeur dans une carte de sommets.
struct VMapRef {
	uint32_t vmap = 0;
	uint32_t offset = 0;
};

// Carte de sommets : UV (dimension 2) ou poids (dimension 1).
struct VMap {
	enum Type : uint8_t { UV = 0, WEIGHT = 1 };

	std::string name;
	uint8_t dimension = 2;
	bool per_face = false; // la carte donne aussi l'indice de face de chaque valeur
	uint8_t type = UV;
	std::vector<float> values; // size() × dimension
	std::vector<uint32_t> vertex_indices;
	std::vector<uint32_t> face_indices; // si per_face

	size_t size() const { return vertex_indices.size(); }
};

struct ObjectMesh {
	std::string name;
	uint16_t version = 0;
	uint8_t flags = 0;
	Aabb bbox;
	std::vector<Vec3> vertices;
	std::vector<ObjectFace> faces;
	std::vector<uint32_t> smoothing_groups; // un par face, 0xFFFFFFFF : face non lissée
	std::vector<std::vector<VMapRef>> vmrefs;
	std::vector<VMap> vmaps;
	// Faces de chaque surface, dans l'ordre du fichier.
	std::vector<std::pair<std::string, std::vector<uint32_t>>> surface_faces;
};

struct EditableObject {
	uint16_t version = 0;
	uint32_t flags = 0;
	std::string user_data;
	std::string lod_reference;
	std::vector<ObjectSurface> surfaces;
	std::vector<ObjectMesh> meshes;
	bool has_skeleton = false; // os et animations : pas encore lus

	const ObjectSurface *find_surface(const std::string &name) const;
};

// Lit un .object. Lève FormatError si le fichier est invalide.
EditableObject read_object(ByteView data);
EditableObject read_object_file(const std::string &path);

// Triangles de l'objet, un lot par surface, dans le repère d'X-Ray. Les normales suivent
// les groupes de lissage. Les sommets identiques d'un même lot sont fusionnés.
std::vector<MeshSurface> build_object_surfaces(const EditableObject &object);

} // namespace boulon
