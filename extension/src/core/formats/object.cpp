#include "core/formats/object.hpp"

#include <cmath>
#include <map>
#include <tuple>
#include <unordered_map>

#include "core/io/chunks.hpp"

namespace boulon {

namespace {

// Identifiants des chunks, voir docs/formats/object.md.
namespace id {
constexpr uint32_t kObject = 0x7777;
constexpr uint32_t kVersion = 0x0900;
constexpr uint32_t kFlags = 0x0903;
constexpr uint32_t kSurfacesV1 = 0x0905;
constexpr uint32_t kSurfacesV2 = 0x0906;
constexpr uint32_t kSurfacesV3 = 0x0907;
constexpr uint32_t kMeshes = 0x0910;
constexpr uint32_t kUserData = 0x0912;
constexpr uint32_t kBones = 0x0913;
constexpr uint32_t kBonesV2 = 0x0921;
constexpr uint32_t kLodReference = 0x0925;

constexpr uint32_t kMeshVersion = 0x1000;
constexpr uint32_t kMeshName = 0x1001;
constexpr uint32_t kMeshFlags = 0x1002;
constexpr uint32_t kMeshBBox = 0x1004;
constexpr uint32_t kMeshVertices = 0x1005;
constexpr uint32_t kMeshFaces = 0x1006;
constexpr uint32_t kMeshVMRefs = 0x1008;
constexpr uint32_t kMeshSurfaceFaces = 0x1009;
constexpr uint32_t kMeshVMapsV2 = 0x1012;
constexpr uint32_t kMeshSmoothing = 0x1013;
} // namespace id

constexpr uint16_t kObjectVersion = 16;
constexpr uint16_t kMeshVersion = 0x11;

std::vector<ObjectSurface> read_surfaces(const Chunk &chunk, uint32_t which) {
	Reader r = chunk.reader();
	const uint32_t count = r.u32();
	std::vector<ObjectSurface> out;
	out.reserve(count);
	for (uint32_t n = 0; n < count; ++n) {
		ObjectSurface s;
		s.name = r.string_z();
		s.engine_shader = r.string_z();
		s.compiler_shader = r.string_z();
		if (which == id::kSurfacesV3) {
			s.game_material = r.string_z();
		}
		s.texture = r.string_z();
		s.vmap = r.string_z();
		s.flags = r.u32();
		s.fvf = r.u32();
		s.tc_count = r.u32();
		out.push_back(std::move(s));
	}
	return out;
}

std::vector<ObjectSurface> read_surfaces_v1(const Chunk &chunk) {
	// Première version : nom, deux shaders, puis u8 « deux côtés », fvf, un nombre de
	// textures et leurs noms, puis autant de cartes UV.
	Reader r = chunk.reader();
	const uint32_t count = r.u32();
	std::vector<ObjectSurface> out;
	for (uint32_t n = 0; n < count; ++n) {
		ObjectSurface s;
		s.name = r.string_z();
		s.engine_shader = r.string_z();
		s.compiler_shader = r.string_z();
		s.flags = r.u8() ? 1u : 0u;
		s.fvf = r.u32();
		s.tc_count = r.u32();
		if (s.tc_count > 1) {
			throw FormatError("surface à plusieurs textures non prise en charge");
		}
		if (s.tc_count == 1) {
			s.texture = r.string_z();
			s.vmap = r.string_z();
		}
		out.push_back(std::move(s));
	}
	return out;
}

ObjectMesh read_mesh(ByteView data) {
	ObjectMesh m;
	{
		Reader r = require_chunk(data, id::kMeshVersion, "version du maillage").reader();
		m.version = r.u16();
		if (m.version != kMeshVersion) {
			throw FormatError("version de maillage inconnue : " + std::to_string(m.version));
		}
	}
	if (auto c = find_chunk(data, id::kMeshName)) {
		m.name = c->reader().string_z();
	}
	if (auto c = find_chunk(data, id::kMeshFlags)) {
		m.flags = c->reader().u8();
	}
	if (auto c = find_chunk(data, id::kMeshBBox)) {
		Reader r = c->reader();
		m.bbox.min = r.vec3();
		m.bbox.max = r.vec3();
	}
	{
		Reader r = require_chunk(data, id::kMeshVertices, "sommets").reader();
		const uint32_t count = r.u32();
		if (static_cast<uint64_t>(count) * 12 > r.remaining()) {
			throw FormatError("nombre de sommets incohérent");
		}
		m.vertices.resize(count);
		for (Vec3 &v : m.vertices) {
			v = r.vec3();
		}
	}
	{
		Reader r = require_chunk(data, id::kMeshFaces, "faces").reader();
		const uint32_t count = r.u32();
		if (static_cast<uint64_t>(count) * 24 > r.remaining()) {
			throw FormatError("nombre de faces incohérent");
		}
		m.faces.resize(count);
		for (ObjectFace &f : m.faces) {
			for (int k = 0; k < 3; ++k) {
				f.vertex[k] = r.u32();
				f.vmref[k] = r.u32();
				if (f.vertex[k] >= m.vertices.size()) {
					throw FormatError("face : indice de sommet hors limites");
				}
			}
		}
	}
	if (auto c = find_chunk(data, id::kMeshSmoothing)) {
		Reader r = c->reader();
		m.smoothing_groups.resize(m.faces.size(), 0xFFFFFFFFu);
		for (uint32_t &sg : m.smoothing_groups) {
			sg = r.u32();
		}
	}
	{
		Reader r = require_chunk(data, id::kMeshVMRefs, "références de cartes").reader();
		const uint32_t count = r.u32();
		m.vmrefs.resize(count);
		for (std::vector<VMapRef> &refs : m.vmrefs) {
			const uint8_t n = r.u8();
			refs.resize(n);
			for (VMapRef &ref : refs) {
				ref.vmap = r.u32();
				ref.offset = r.u32();
			}
		}
	}
	{
		Reader r = require_chunk(data, id::kMeshSurfaceFaces, "faces par surface").reader();
		const uint16_t count = r.u16();
		for (uint16_t n = 0; n < count; ++n) {
			std::string name = r.string_z();
			const uint32_t face_count = r.u32();
			if (static_cast<uint64_t>(face_count) * 4 > r.remaining()) {
				throw FormatError("nombre de faces de surface incohérent");
			}
			std::vector<uint32_t> faces(face_count);
			for (uint32_t &f : faces) {
				f = r.u32();
				if (f >= m.faces.size()) {
					throw FormatError("surface : indice de face hors limites");
				}
			}
			m.surface_faces.emplace_back(std::move(name), std::move(faces));
		}
	}
	{
		Reader r = require_chunk(data, id::kMeshVMapsV2, "cartes de sommets").reader();
		const uint32_t count = r.u32();
		m.vmaps.resize(count);
		for (VMap &vm : m.vmaps) {
			vm.name = r.string_z();
			vm.dimension = r.u8();
			vm.per_face = r.u8() != 0;
			vm.type = r.u8();
			const uint32_t size = r.u32();
			const uint64_t need = static_cast<uint64_t>(size) * (4u * vm.dimension + 4u + (vm.per_face ? 4u : 0u));
			if (vm.dimension == 0 || vm.dimension > 4 || need > r.remaining()) {
				throw FormatError("carte de sommets « " + vm.name + " » incohérente");
			}
			vm.values.resize(static_cast<size_t>(size) * vm.dimension);
			for (float &f : vm.values) {
				f = r.f32();
			}
			vm.vertex_indices.resize(size);
			for (uint32_t &v : vm.vertex_indices) {
				v = r.u32();
			}
			if (vm.per_face) {
				vm.face_indices.resize(size);
				for (uint32_t &f : vm.face_indices) {
					f = r.u32();
				}
			}
		}
	}
	return m;
}

} // namespace

const ObjectSurface *EditableObject::find_surface(const std::string &name) const {
	for (const ObjectSurface &s : surfaces) {
		if (s.name == name) {
			return &s;
		}
	}
	return nullptr;
}

EditableObject read_object(ByteView file) {
	const Chunk body = require_chunk(file, id::kObject, "corps de l'objet");
	const ByteView data = body.data();

	EditableObject obj;
	obj.version = require_chunk(data, id::kVersion, "version").reader().u16();
	if (obj.version != kObjectVersion) {
		throw FormatError("version d'objet inconnue : " + std::to_string(obj.version));
	}
	if (auto c = find_chunk(data, id::kFlags)) {
		obj.flags = c->reader().u32();
	}
	if (auto c = find_chunk(data, id::kUserData)) {
		obj.user_data = c->reader().string_z();
	}
	if (auto c = find_chunk(data, id::kLodReference)) {
		obj.lod_reference = c->reader().string_z();
	}
	if (auto c = find_chunk(data, id::kSurfacesV3)) {
		obj.surfaces = read_surfaces(*c, id::kSurfacesV3);
	} else if (auto c2 = find_chunk(data, id::kSurfacesV2)) {
		obj.surfaces = read_surfaces(*c2, id::kSurfacesV2);
	} else if (auto c1 = find_chunk(data, id::kSurfacesV1)) {
		obj.surfaces = read_surfaces_v1(*c1);
	} else {
		throw FormatError("objet sans surfaces");
	}
	obj.has_skeleton = find_chunk(data, id::kBones).has_value() || find_chunk(data, id::kBonesV2).has_value();

	const Chunk meshes = require_chunk(data, id::kMeshes, "maillages");
	for (const ChunkHeader &h : list_chunks(meshes.data())) {
		const Chunk mesh = open_chunk(h);
		obj.meshes.push_back(read_mesh(mesh.data()));
	}
	return obj;
}

EditableObject read_object_file(const std::string &path) {
	const Bytes data = read_file(path);
	try {
		return read_object(data);
	} catch (const FormatError &e) {
		throw FormatError(path + " : " + e.what());
	}
}

namespace {

// Clé de fusion des sommets d'un lot : sommet d'origine, UV et normale.
struct CornerKey {
	uint32_t vertex;
	float u, v;
	int32_t nx, ny, nz; // normale quantifiée

	bool operator<(const CornerKey &o) const {
		return std::tie(vertex, u, v, nx, ny, nz) < std::tie(o.vertex, o.u, o.v, o.nx, o.ny, o.nz);
	}
};

int32_t quantize(float f) {
	return static_cast<int32_t>(std::lround(f * 4096.0f));
}

// Coordonnées UV d'un coin de face : première référence vers une carte UV.
Vec2 corner_uv(const ObjectMesh &m, uint32_t vmref) {
	if (vmref >= m.vmrefs.size()) {
		return {};
	}
	for (const VMapRef &ref : m.vmrefs[vmref]) {
		if (ref.vmap < m.vmaps.size()) {
			const VMap &vm = m.vmaps[ref.vmap];
			if (vm.type == VMap::UV && vm.dimension == 2 && ref.offset < vm.size()) {
				return { vm.values[ref.offset * 2], vm.values[ref.offset * 2 + 1] };
			}
		}
	}
	return {};
}

} // namespace

std::vector<MeshSurface> build_object_surfaces(const EditableObject &object) {
	// Un lot par surface, quel que soit le maillage d'origine.
	std::map<std::string, size_t> surface_index;
	std::vector<MeshSurface> out;
	std::vector<std::map<CornerKey, uint32_t>> dedup;

	for (const ObjectMesh &m : object.meshes) {
		// Normales des faces.
		std::vector<Vec3> face_normal(m.faces.size());
		for (size_t f = 0; f < m.faces.size(); ++f) {
			const ObjectFace &face = m.faces[f];
			const Vec3 &a = m.vertices[face.vertex[0]];
			const Vec3 &b = m.vertices[face.vertex[1]];
			const Vec3 &c = m.vertices[face.vertex[2]];
			face_normal[f] = normalized(cross(b - a, c - a));
		}
		// Faces adjacentes à chaque sommet.
		std::vector<std::vector<uint32_t>> vertex_faces(m.vertices.size());
		for (size_t f = 0; f < m.faces.size(); ++f) {
			for (uint32_t v : m.faces[f].vertex) {
				vertex_faces[v].push_back(static_cast<uint32_t>(f));
			}
		}
		auto smoothing = [&](size_t f) -> uint32_t {
			return f < m.smoothing_groups.size() ? m.smoothing_groups[f] : 0xFFFFFFFFu;
		};
		auto corner_normal = [&](uint32_t f, uint32_t v) {
			const uint32_t sg = smoothing(f);
			if (sg == 0xFFFFFFFFu || sg == 0) {
				return face_normal[f];
			}
			Vec3 sum{};
			for (uint32_t g : vertex_faces[v]) {
				if (g == f || (smoothing(g) != 0xFFFFFFFFu && (smoothing(g) & sg) != 0)) {
					sum = sum + face_normal[g];
				}
			}
			return normalized(sum);
		};

		for (const auto &[surface_name, faces] : m.surface_faces) {
			auto it = surface_index.find(surface_name);
			if (it == surface_index.end()) {
				MeshSurface s;
				s.material_name = surface_name;
				if (const ObjectSurface *os = object.find_surface(surface_name)) {
					s.texture = os->texture;
					s.shader = os->engine_shader;
					s.two_sided = os->two_sided();
				}
				it = surface_index.emplace(surface_name, out.size()).first;
				out.push_back(std::move(s));
				dedup.emplace_back();
			}
			MeshSurface &s = out[it->second];
			std::map<CornerKey, uint32_t> &seen = dedup[it->second];

			for (uint32_t f : faces) {
				const ObjectFace &face = m.faces[f];
				for (int k = 0; k < 3; ++k) {
					const uint32_t v = face.vertex[k];
					const Vec2 uv = corner_uv(m, face.vmref[k]);
					const Vec3 n = corner_normal(f, v);
					const CornerKey key{ v, uv.x, uv.y, quantize(n.x), quantize(n.y), quantize(n.z) };
					auto [pos, inserted] = seen.emplace(key, static_cast<uint32_t>(s.positions.size()));
					if (inserted) {
						s.positions.push_back(m.vertices[v]);
						s.normals.push_back(n);
						s.uvs.push_back(uv);
					}
					s.indices.push_back(pos->second);
				}
			}
		}
		// Les indices de sommets ne sont valables que dans un maillage.
		for (auto &d : dedup) {
			d.clear();
		}
	}
	return out;
}

} // namespace boulon
