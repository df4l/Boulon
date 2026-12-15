#include "core/formats/scene.hpp"

#include <algorithm>
#include <filesystem>

#include "core/io/chunks.hpp"

namespace boulon {

namespace {

// Identifiants des chunks, voir docs/formats/scene.md.
namespace id {
constexpr uint32_t kLevelVersion = 0x9DF3;
constexpr uint32_t kLevelOptions = 0x7711;
constexpr uint32_t kOptionsName = 0x7802;
constexpr uint32_t kGuid = 0x7000;
constexpr uint32_t kCamera = 0x7709;

constexpr uint32_t kPartClassBase = 0x8000;
constexpr uint32_t kPartObjectCount = 0x0002;
constexpr uint32_t kPartObjects = 0x0003;
constexpr uint32_t kItemClass = 0x7703;
constexpr uint32_t kItemBody = 0x7777;

constexpr uint32_t kCustomFlags = 0xF906;
constexpr uint32_t kCustomName = 0xF907;
constexpr uint32_t kCustomTransform = 0xF903;

constexpr uint32_t kObjectReference = 0x0902;
constexpr uint32_t kGroupMembers = 0x0005;
constexpr uint32_t kLightParams = 0xB442;
constexpr uint32_t kGlowRadius = 0xC413;
constexpr uint32_t kGlowShader = 0xC414;
constexpr uint32_t kGlowTexture = 0xC415;
} // namespace id

constexpr uint32_t kSceneVersion = 5;

void read_item_body(SceneItem &item, ByteView body) {
	if (auto c = find_chunk(body, id::kCustomFlags)) {
		item.flags = c->reader().u32();
	}
	if (auto c = find_chunk(body, id::kCustomName)) {
		item.name = c->reader().string_z();
	}
	if (auto c = find_chunk(body, id::kCustomTransform)) {
		Reader r = c->reader();
		item.position = r.vec3();
		item.rotation = r.vec3();
		item.scale = r.vec3();
	}

	switch (item.cls) {
		case SceneClass::SceneObject:
			if (auto c = find_chunk(body, id::kObjectReference)) {
				Reader r = c->reader();
				r.skip(8); // date du fichier de l'objet, puis un champ réservé
				item.reference = r.string_z();
			}
			break;
		case SceneClass::Group:
			if (auto c = find_chunk(body, id::kGroupMembers)) {
				Reader r = c->reader();
				const uint32_t count = r.u32();
				for (uint32_t n = 0; n < count && !r.eof(); ++n) {
					item.members.push_back(r.string_z());
				}
			}
			break;
		case SceneClass::Light:
			if (auto c = find_chunk(body, id::kLightParams)) {
				Reader r = c->reader();
				SceneLight &l = item.light;
				l.type = r.u32();
				for (float &f : l.color) {
					f = r.f32();
				}
				l.brightness = r.f32();
				l.range = r.f32();
				for (float &f : l.attenuation) {
					f = r.f32();
				}
				l.cone = r.f32();
			}
			break;
		case SceneClass::Glow:
			if (auto c = find_chunk(body, id::kGlowRadius)) {
				item.glow.radius = c->reader().f32();
			}
			if (auto c = find_chunk(body, id::kGlowShader)) {
				item.glow.shader = c->reader().string_z();
			}
			if (auto c = find_chunk(body, id::kGlowTexture)) {
				item.glow.texture = c->reader().string_z();
			}
			break;
		default:
			break;
	}
}

} // namespace

const char *scene_class_name(SceneClass c) {
	switch (c) {
		case SceneClass::Group: return "group";
		case SceneClass::Glow: return "glow";
		case SceneClass::SceneObject: return "scene_object";
		case SceneClass::Light: return "light";
		case SceneClass::Shape: return "shape";
		case SceneClass::SoundSource: return "sound_src";
		case SceneClass::Spawn: return "spawn";
		case SceneClass::Way: return "way";
		case SceneClass::Sector: return "sector";
		case SceneClass::Portal: return "portal";
		case SceneClass::SoundEnvironment: return "sound_env";
		case SceneClass::ParticleSystem: return "ps";
		case SceneClass::DetailObjects: return "detail_object";
		case SceneClass::AIMap: return "ai_map";
		case SceneClass::Wallmark: return "wallmark";
	}
	return "unknown";
}

size_t Scene::count(SceneClass c) const {
	size_t n = 0;
	for (const ScenePart &p : parts) {
		for (const SceneItem &i : p.items) {
			n += i.cls == c ? 1 : 0;
		}
	}
	return n;
}

ScenePart read_scene_part(ByteView data) {
	ScenePart part;
	const ChunkHeader *body_header = nullptr;
	const std::vector<ChunkHeader> top = list_chunks(data);
	for (const ChunkHeader &h : top) {
		if (h.id >= id::kPartClassBase && h.id <= id::kPartClassBase + 0xFF) {
			body_header = &h;
			break;
		}
	}
	if (!body_header) {
		throw FormatError("fichier .part sans bloc d'objets");
	}
	part.cls = static_cast<SceneClass>(body_header->id - id::kPartClassBase);
	const Chunk body = open_chunk(*body_header);

	// L'herbe, la carte IA et les traces (wallmarks) ont un format propre, sans liste
	// d'objets : ils seront lus plus tard.
	if (part.cls == SceneClass::DetailObjects || part.cls == SceneClass::AIMap || part.cls == SceneClass::Wallmark) {
		return part;
	}
	const std::optional<Chunk> list = find_chunk(body.data(), id::kPartObjects);
	if (!list) {
		return part;
	}
	for (const ChunkHeader &h : list_chunks(list->data())) {
		const Chunk entry = open_chunk(h);
		SceneItem item;
		item.cls = part.cls;
		if (auto c = find_chunk(entry.data(), id::kItemClass)) {
			item.cls = static_cast<SceneClass>(c->reader().u32());
		}
		if (auto c = find_chunk(entry.data(), id::kItemBody)) {
			read_item_body(item, c->data());
		}
		part.items.push_back(std::move(item));
	}
	if (auto c = find_chunk(body.data(), id::kPartObjectCount)) {
		const uint32_t declared = c->reader().u32();
		if (declared != part.items.size()) {
			throw FormatError("nombre d'objets annoncé (" + std::to_string(declared) + ") différent du nombre lu (" +
					std::to_string(part.items.size()) + ")");
		}
	}
	return part;
}

Scene read_scene_file(const std::string &level_path) {
	namespace fs = std::filesystem;
	const Bytes data = read_file(level_path);

	Scene scene;
	try {
		scene.version = require_chunk(data, id::kLevelVersion, "version").reader().u32();
		if (scene.version != kSceneVersion) {
			throw FormatError("version de scène inconnue : " + std::to_string(scene.version));
		}
		if (auto opt = find_chunk(data, id::kLevelOptions)) {
			if (auto c = find_chunk(opt->data(), id::kOptionsName)) {
				scene.name = c->reader().string_z();
			}
		}
		if (auto c = find_chunk(data, id::kGuid)) {
			c->reader().read(scene.guid.data(), scene.guid.size());
		}
		if (auto c = find_chunk(data, id::kCamera)) {
			Reader r = c->reader();
			scene.camera_position = r.vec3();
			scene.camera_rotation = r.vec3();
		}
	} catch (const FormatError &e) {
		throw FormatError(level_path + " : " + e.what());
	}

	// Les .part sont dans un dossier qui porte le nom du fichier .level.
	const fs::path level(fs::u8path(level_path));
	const fs::path dir = level.parent_path() / level.stem();
	std::error_code ec;
	if (!fs::is_directory(dir, ec)) {
		return scene;
	}
	std::vector<fs::path> files;
	for (const fs::directory_entry &e : fs::directory_iterator(dir, ec)) {
		if (e.is_regular_file() && e.path().extension() == ".part") {
			files.push_back(e.path());
		}
	}
	std::sort(files.begin(), files.end());
	for (const fs::path &p : files) {
		try {
			ScenePart part = read_scene_part(read_file(p.u8string()));
			part.file_name = p.filename().u8string();
			scene.parts.push_back(std::move(part));
		} catch (const FormatError &e) {
			scene.warnings.push_back(p.filename().u8string() + " : " + e.what());
		}
	}
	return scene;
}

} // namespace boulon
