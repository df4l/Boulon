#pragma once

#include <memory>
#include <string>
#include <vector>

#include "core/io/reader.hpp"
#include "core/mesh.hpp"

namespace boulon {

// Un niveau compilé, tel que le charge le jeu : le fichier « level » (shaders, visuels,
// lumières, secteurs…) et « level.geom » (tampons de sommets et d'indices).
// Voir docs/formats/level.md. Les coordonnées restent dans le repère d'X-Ray.

struct LevelShader {
	std::string shader; // ex. def_shaders\def_trans
	std::vector<std::string> textures; // base, puis cartes de lumière éventuelles
};

// Description d'un champ de sommet, à la manière de Direct3D 9.
struct VertexElement {
	enum Type : uint8_t { Float1 = 0, Float2 = 1, Float3 = 2, Float4 = 3, Color = 4, UByte4 = 5, Short2 = 6, Short4 = 7 };
	enum Usage : uint8_t { Position = 0, Normal = 3, TexCoord = 5, Tangent = 6, Binormal = 7, Color0 = 10 };

	uint16_t stream = 0;
	uint16_t offset = 0;
	uint8_t type = 0;
	uint8_t method = 0;
	uint8_t usage = 0;
	uint8_t usage_index = 0;
};

uint32_t vertex_element_size(uint8_t type);

struct VertexBuffer {
	std::vector<VertexElement> format;
	uint32_t stride = 0;
	uint32_t count = 0;
	ByteView data; // count × stride octets, dans le fichier level.geom
};

struct IndexBuffer {
	uint32_t count = 0;
	ByteView data; // count × u16
};

struct SlideWindow {
	uint32_t offset = 0; // premier indice
	uint16_t triangles = 0;
	uint16_t vertices = 0;
};

enum class VisualType : uint8_t {
	Normal = 0,
	Hierarchy = 1,
	Progressive = 2,
	Lod = 6,
	TreeStatic = 7,
	TreeProgressive = 11,
};

struct LevelVisual {
	uint8_t type = 0;
	uint16_t shader = 0; // indice dans CompiledLevel::shaders
	Aabb box;

	bool has_geometry = false;
	uint32_t vb = 0, vb_base = 0, vb_count = 0;
	uint32_t ib = 0, ib_base = 0, ib_count = 0;

	std::vector<uint32_t> children; // hiérarchies et LOD
	std::vector<SlideWindow> lods; // maillages progressifs : niveau 0 = le plus détaillé
	int32_t swi = -1; // arbres progressifs : indice dans CompiledLevel::swis
	bool has_tree_transform = false;
	Transform tree_transform; // arbres : position dans le niveau
};

struct CompiledLevel {
	uint16_t xrlc_version = 0;
	uint16_t xrlc_quality = 0;
	std::vector<LevelShader> shaders;
	std::vector<LevelVisual> visuals;
	std::vector<VertexBuffer> vertex_buffers;
	std::vector<IndexBuffer> index_buffers;
	std::vector<std::vector<SlideWindow>> swis;
	std::vector<std::string> warnings;

	// Les octets des deux fichiers : les tampons y pointent.
	std::shared_ptr<Bytes> level_bytes;
	std::shared_ptr<Bytes> geom_bytes;
};

// Lit « level » et « level.geom » dans un dossier de niveau. Lève FormatError si l'un des
// deux manque ou est invalide.
CompiledLevel read_compiled_level(const std::string &level_dir);
CompiledLevel read_compiled_level(Bytes level, Bytes geom);

// Triangles de tous les visuels affichables, regroupés par shader, dans le repère d'X-Ray.
// Les arbres sont placés par leur matrice ; les maillages progressifs sont pris à leur
// niveau de détail maximal.
std::vector<MeshSurface> build_level_surfaces(const CompiledLevel &level);

} // namespace boulon
