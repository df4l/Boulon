#pragma once

#include <array>
#include <string>
#include <vector>

#include "core/coords.hpp"
#include "core/io/reader.hpp"

namespace boulon {

// Une scène de l'éditeur de niveaux : un fichier .level (options, caméra) et, à côté, un
// dossier du même nom qui contient un fichier .part par type d'objet. Voir
// docs/formats/scene.md. Les coordonnées restent dans le repère d'X-Ray.

enum class SceneClass : uint32_t {
	Group = 0,
	Glow = 1,
	SceneObject = 2,
	Light = 3,
	Shape = 4,
	SoundSource = 5,
	Spawn = 6,
	Way = 7,
	Sector = 8,
	Portal = 9,
	SoundEnvironment = 10,
	ParticleSystem = 11,
	DetailObjects = 12,
	AIMap = 13,
	Wallmark = 14,
};

const char *scene_class_name(SceneClass c);

struct SceneLight {
	uint32_t type = 1; // 1 : point, 2 : projecteur, 3 : directionnelle
	float color[4] = { 1, 1, 1, 0 };
	float brightness = 1.0f;
	float range = 1.0f;
	float attenuation[3] = { 1, 0, 0 };
	float cone = 0.0f; // angle d'ouverture en radians (projecteur)
};

struct SceneGlow {
	float radius = 1.0f;
	std::string texture;
	std::string shader;
};

// Un élément de scène, quel que soit son type. Les champs propres à un type ne sont
// renseignés que pour ce type.
struct SceneItem {
	SceneClass cls = SceneClass::SceneObject;
	std::string name;
	uint32_t flags = 0;
	Vec3 position{};
	Vec3 rotation{}; // angles X, Y, Z en radians, tels que stockés
	Vec3 scale{ 1.0f, 1.0f, 1.0f };

	std::string reference; // objet de scène : chemin dans rawdata/objects, sans extension
	std::vector<std::string> members; // groupe : noms des objets membres
	SceneLight light;
	SceneGlow glow;

	Transform transform() const { return object_transform(position, rotation, scale); }
};

struct ScenePart {
	std::string file_name; // ex. scene_object.part
	SceneClass cls = SceneClass::SceneObject;
	std::vector<SceneItem> items;
};

struct Scene {
	uint32_t version = 0;
	std::string name; // nom du niveau dans les options
	std::array<uint8_t, 16> guid{};
	Vec3 camera_position{};
	Vec3 camera_rotation{};
	std::vector<ScenePart> parts;
	std::vector<std::string> warnings; // ce qui n'a pas pu être lu, sans être bloquant

	size_t count(SceneClass c) const;
};

// Lit un .level et les .part de son dossier (s'il existe). Lève FormatError si le .level
// est invalide ; un .part illisible est signalé dans warnings.
Scene read_scene_file(const std::string &level_path);

// Lit le contenu d'un .part.
ScenePart read_scene_part(ByteView data);

} // namespace boulon
