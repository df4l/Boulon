#include "core/formats/level.hpp"

#include <algorithm>
#include <filesystem>
#include <map>

#include "core/io/chunks.hpp"

namespace boulon {

namespace {

// Identifiants des chunks, voir docs/formats/level.md.
namespace id {
constexpr uint32_t kHeader = 1;
constexpr uint32_t kShaders = 2;
constexpr uint32_t kVisuals = 3;
constexpr uint32_t kVertexBuffers = 9;
constexpr uint32_t kIndexBuffers = 10;
constexpr uint32_t kSwis = 11;

constexpr uint32_t kOgfHeader = 1;
constexpr uint32_t kOgfSwiData = 6;
constexpr uint32_t kOgfVertexContainer = 7;
constexpr uint32_t kOgfIndexContainer = 8;
constexpr uint32_t kOgfChildrenLinks = 10;
constexpr uint32_t kOgfTreeDef = 12;
constexpr uint32_t kOgfSwiContainer = 20;
constexpr uint32_t kOgfGeometryContainer = 21;
} // namespace id

constexpr uint16_t kXrlcVersion = 14; // Shadow of Chernobyl
constexpr uint8_t kOgfVersion = 4;
constexpr size_t kMaxVertexElements = 64; // garde-fou

std::vector<LevelShader> read_shaders(const Chunk &chunk) {
	Reader r = chunk.reader();
	const uint32_t count = r.u32();
	std::vector<LevelShader> out(count);
	for (LevelShader &s : out) {
		const std::string text = r.string_z();
		const size_t slash = text.find('/');
		if (slash == std::string::npos) {
			s.shader = text;
			continue;
		}
		s.shader = text.substr(0, slash);
		size_t start = slash + 1;
		while (start <= text.size()) {
			const size_t comma = text.find(',', start);
			const size_t end = comma == std::string::npos ? text.size() : comma;
			s.textures.push_back(text.substr(start, end - start));
			if (comma == std::string::npos) {
				break;
			}
			start = comma + 1;
		}
	}
	return out;
}

std::vector<SlideWindow> read_slide_windows(Reader &r) {
	r.skip(16); // réservé
	const uint32_t count = r.u32();
	if (static_cast<uint64_t>(count) * 8 > r.remaining()) {
		throw FormatError("nombre de niveaux de détail incohérent");
	}
	std::vector<SlideWindow> out(count);
	for (SlideWindow &w : out) {
		w.offset = r.u32();
		w.triangles = r.u16();
		w.vertices = r.u16();
	}
	return out;
}

LevelVisual read_visual(ByteView data) {
	LevelVisual v;
	{
		Reader r = require_chunk(data, id::kOgfHeader, "en-tête OGF").reader();
		const uint8_t version = r.u8();
		if (version != kOgfVersion) {
			throw FormatError("version OGF inconnue : " + std::to_string(version));
		}
		v.type = r.u8();
		v.shader = r.u16();
		v.box.min = r.vec3();
		v.box.max = r.vec3();
	}
	if (auto c = find_chunk(data, id::kOgfGeometryContainer)) {
		Reader r = c->reader();
		v.vb = r.u32();
		v.vb_base = r.u32();
		v.vb_count = r.u32();
		v.ib = r.u32();
		v.ib_base = r.u32();
		v.ib_count = r.u32();
		v.has_geometry = true;
	} else if (auto vc = find_chunk(data, id::kOgfVertexContainer)) {
		if (auto ic = find_chunk(data, id::kOgfIndexContainer)) {
			Reader rv = vc->reader();
			v.vb = rv.u32();
			v.vb_base = rv.u32();
			v.vb_count = rv.u32();
			Reader ri = ic->reader();
			v.ib = ri.u32();
			v.ib_base = ri.u32();
			v.ib_count = ri.u32();
			v.has_geometry = true;
		}
	}
	if (auto c = find_chunk(data, id::kOgfChildrenLinks)) {
		Reader r = c->reader();
		const uint32_t count = r.u32();
		if (static_cast<uint64_t>(count) * 4 > r.remaining()) {
			throw FormatError("nombre d'enfants incohérent");
		}
		v.children.resize(count);
		for (uint32_t &child : v.children) {
			child = r.u32();
		}
	}
	if (auto c = find_chunk(data, id::kOgfSwiData)) {
		Reader r = c->reader();
		v.lods = read_slide_windows(r);
	}
	if (auto c = find_chunk(data, id::kOgfSwiContainer)) {
		v.swi = static_cast<int32_t>(c->reader().u32());
	}
	if (auto c = find_chunk(data, id::kOgfTreeDef)) {
		Reader r = c->reader();
		float m[16];
		for (float &f : m) {
			f = r.f32();
		}
		v.tree_transform.i = { m[0], m[1], m[2] };
		v.tree_transform.j = { m[4], m[5], m[6] };
		v.tree_transform.k = { m[8], m[9], m[10] };
		v.tree_transform.c = { m[12], m[13], m[14] };
		v.has_tree_transform = true;
	}
	return v;
}

void read_geometry(CompiledLevel &level, ByteView geom) {
	{
		Reader r = require_chunk(geom, id::kVertexBuffers, "tampons de sommets").reader();
		const uint32_t count = r.u32();
		for (uint32_t n = 0; n < count; ++n) {
			VertexBuffer vb;
			for (;;) {
				VertexElement e;
				e.stream = r.u16();
				e.offset = r.u16();
				e.type = r.u8();
				e.method = r.u8();
				e.usage = r.u8();
				e.usage_index = r.u8();
				if (e.stream == 0xFF) {
					break; // fin de la déclaration
				}
				if (vb.format.size() >= kMaxVertexElements) {
					throw FormatError("déclaration de sommets trop longue");
				}
				const uint32_t size = vertex_element_size(e.type);
				if (size == 0) {
					throw FormatError("type de champ de sommet inconnu : " + std::to_string(e.type));
				}
				vb.stride = std::max<uint32_t>(vb.stride, e.offset + size);
				vb.format.push_back(e);
			}
			vb.count = r.u32();
			vb.data = r.bytes(static_cast<size_t>(vb.count) * vb.stride);
			level.vertex_buffers.push_back(std::move(vb));
		}
	}
	{
		Reader r = require_chunk(geom, id::kIndexBuffers, "tampons d'indices").reader();
		const uint32_t count = r.u32();
		for (uint32_t n = 0; n < count; ++n) {
			IndexBuffer ib;
			ib.count = r.u32();
			ib.data = r.bytes(static_cast<size_t>(ib.count) * 2);
			level.index_buffers.push_back(ib);
		}
	}
	if (auto c = find_chunk(geom, id::kSwis)) {
		Reader r = c->reader();
		const uint32_t count = r.u32();
		for (uint32_t n = 0; n < count; ++n) {
			level.swis.push_back(read_slide_windows(r));
		}
	}
}

} // namespace

uint32_t vertex_element_size(uint8_t type) {
	switch (type) {
		case VertexElement::Float1: return 4;
		case VertexElement::Float2: return 8;
		case VertexElement::Float3: return 12;
		case VertexElement::Float4: return 16;
		case VertexElement::Color: return 4;
		case VertexElement::UByte4: return 4;
		case VertexElement::Short2: return 4;
		case VertexElement::Short4: return 8;
		default: return 0;
	}
}

CompiledLevel read_compiled_level(Bytes level_data, Bytes geom_data) {
	CompiledLevel level;
	level.level_bytes = std::make_shared<Bytes>(std::move(level_data));
	level.geom_bytes = std::make_shared<Bytes>(std::move(geom_data));
	const ByteView data(*level.level_bytes);

	{
		Reader r = require_chunk(data, id::kHeader, "en-tête").reader();
		level.xrlc_version = r.u16();
		level.xrlc_quality = r.u16();
		if (level.xrlc_version != kXrlcVersion) {
			throw FormatError("version de niveau inconnue : " + std::to_string(level.xrlc_version) +
					" (Shadow of Chernobyl : 14)");
		}
	}
	level.shaders = read_shaders(require_chunk(data, id::kShaders, "shaders"));

	const Chunk visuals = require_chunk(data, id::kVisuals, "visuels");
	for (const ChunkHeader &h : list_chunks(visuals.data())) {
		const Chunk c = open_chunk(h);
		try {
			level.visuals.push_back(read_visual(c.data()));
		} catch (const FormatError &e) {
			level.warnings.push_back("visuel " + std::to_string(h.id) + " : " + e.what());
			level.visuals.emplace_back(); // garde la numérotation, utilisée par les hiérarchies
		}
	}

	read_geometry(level, *level.geom_bytes);
	return level;
}

CompiledLevel read_compiled_level(const std::string &level_dir) {
	namespace fs = std::filesystem;
	const fs::path dir(fs::u8path(level_dir));
	const std::string level_path = (dir / "level").u8string();
	const std::string geom_path = (dir / "level.geom").u8string();
	try {
		return read_compiled_level(read_file(level_path), read_file(geom_path));
	} catch (const FormatError &e) {
		throw FormatError(level_dir + " : " + e.what());
	}
}

namespace {

// Lecture des sommets d'un tampon, quel que soit son format.
class VertexDecoder {
public:
	explicit VertexDecoder(const VertexBuffer &p_vb) :
			vb_(p_vb) {
		for (const VertexElement &e : vb_.format) {
			if (e.stream != 0) {
				continue;
			}
			switch (e.usage) {
				case VertexElement::Position:
					position_ = &e;
					break;
				case VertexElement::Normal:
					normal_ = &e;
					break;
				case VertexElement::Tangent:
					tangent_ = &e;
					break;
				case VertexElement::Binormal:
					binormal_ = &e;
					break;
				case VertexElement::TexCoord:
					if (e.usage_index == 0) {
						uv_ = &e;
					}
					break;
				default:
					break;
			}
		}
	}

	bool valid() const { return position_ && position_->type == VertexElement::Float3; }

	Vec3 position(uint32_t v) const { return read_vec3(v, *position_); }

	Vec3 normal(uint32_t v) const {
		if (!normal_) {
			return { 0.0f, 1.0f, 0.0f };
		}
		if (normal_->type == VertexElement::Color) {
			const uint8_t *p = at(v, *normal_);
			// Octets B, G, R, A : la normale est (R, G, B) ramenée de [0, 1] à [-1, 1].
			return normalized({ p[2] / 127.5f - 1.0f, p[1] / 127.5f - 1.0f, p[0] / 127.5f - 1.0f });
		}
		return normalized(read_vec3(v, *normal_));
	}

	Vec2 uv(uint32_t v) const {
		if (!uv_) {
			return {};
		}
		const uint8_t *p = at(v, *uv_);
		switch (uv_->type) {
			case VertexElement::Float2: {
				Reader r(ByteView(p, 8));
				const float u = r.f32();
				return { u, r.f32() };
			}
			case VertexElement::Short2: {
				// Géométrie statique : (entier + correction) × 32 / 32768, la correction (0 à 1)
				// étant stockée dans l'octet A de la tangente et de la binormale.
				Reader r(ByteView(p, 4));
				const float su = r.s16();
				const float sv = r.s16();
				const float du = tangent_ && tangent_->type == VertexElement::Color ? at(v, *tangent_)[3] / 255.0f : 0.0f;
				const float dv = binormal_ && binormal_->type == VertexElement::Color ? at(v, *binormal_)[3] / 255.0f : 0.0f;
				constexpr float kScale = 32.0f / 32768.0f;
				return { (su + du) * kScale, (sv + dv) * kScale };
			}
			case VertexElement::Short4: {
				// Arbres : entiers × 16 / 32768.
				Reader r(ByteView(p, 4));
				constexpr float kScale = 16.0f / 32768.0f;
				const float su = r.s16();
				return { su * kScale, r.s16() * kScale };
			}
			default:
				return {};
		}
	}

private:
	const uint8_t *at(uint32_t v, const VertexElement &e) const {
		return vb_.data.data + static_cast<size_t>(v) * vb_.stride + e.offset;
	}
	Vec3 read_vec3(uint32_t v, const VertexElement &e) const {
		Reader r(ByteView(at(v, e), 12));
		return r.vec3();
	}

	const VertexBuffer &vb_;
	const VertexElement *position_ = nullptr;
	const VertexElement *normal_ = nullptr;
	const VertexElement *tangent_ = nullptr;
	const VertexElement *binormal_ = nullptr;
	const VertexElement *uv_ = nullptr;
};

uint16_t read_index(const IndexBuffer &ib, size_t i) {
	return static_cast<uint16_t>(ib.data.data[i * 2] | (ib.data.data[i * 2 + 1] << 8));
}

} // namespace

std::vector<MeshSurface> build_level_surfaces(const CompiledLevel &level) {
	std::map<uint16_t, MeshSurface> by_shader;

	for (const LevelVisual &v : level.visuals) {
		if (!v.has_geometry || v.vb >= level.vertex_buffers.size() || v.ib >= level.index_buffers.size()) {
			continue;
		}
		const VertexBuffer &vb = level.vertex_buffers[v.vb];
		const IndexBuffer &ib = level.index_buffers[v.ib];
		VertexDecoder decoder(vb);
		if (!decoder.valid()) {
			continue;
		}

		// Plage d'indices et de sommets à prendre.
		uint32_t first_index = v.ib_base;
		uint32_t index_count = v.ib_count;
		uint32_t vertex_count = v.vb_count;
		const std::vector<SlideWindow> *lods = nullptr;
		if (!v.lods.empty()) {
			lods = &v.lods;
		} else if (v.swi >= 0 && static_cast<size_t>(v.swi) < level.swis.size()) {
			lods = &level.swis[v.swi];
		}
		if (lods && !lods->empty()) {
			first_index = v.ib_base + (*lods)[0].offset;
			index_count = static_cast<uint32_t>((*lods)[0].triangles) * 3;
			vertex_count = (*lods)[0].vertices;
		}
		if (static_cast<uint64_t>(first_index) + index_count > ib.count ||
				static_cast<uint64_t>(v.vb_base) + vertex_count > vb.count) {
			continue; // plage incohérente : on ignore ce visuel plutôt que de lire n'importe où
		}

		// Indices d'abord : un visuel dont un indice sort de sa plage est ignoré en entier.
		std::vector<uint32_t> local(index_count);
		bool bad = false;
		for (uint32_t i = 0; i < index_count && !bad; ++i) {
			local[i] = read_index(ib, first_index + i);
			bad = local[i] >= vertex_count;
		}
		if (bad) {
			continue;
		}

		MeshSurface &s = by_shader[v.shader];
		if (s.positions.empty() && v.shader < level.shaders.size()) {
			const LevelShader &sh = level.shaders[v.shader];
			s.shader = sh.shader;
			s.texture = sh.textures.empty() ? std::string() : sh.textures[0];
		}
		const uint32_t base = static_cast<uint32_t>(s.positions.size());
		for (uint32_t i = 0; i < vertex_count; ++i) {
			const uint32_t src = v.vb_base + i;
			Vec3 p = decoder.position(src);
			Vec3 n = decoder.normal(src);
			if (v.has_tree_transform) {
				p = v.tree_transform.apply(p);
				n = normalized(v.tree_transform.apply_vector(n));
			}
			s.positions.push_back(p);
			s.normals.push_back(n);
			s.uvs.push_back(decoder.uv(src));
		}
		for (uint32_t idx : local) {
			s.indices.push_back(base + idx);
		}
	}

	std::vector<MeshSurface> out;
	for (auto &[shader, surface] : by_shader) {
		if (!surface.indices.empty()) {
			out.push_back(std::move(surface));
		}
	}
	return out;
}

} // namespace boulon
