#pragma once

#include <string>

namespace boulon {

enum class AlphaMode {
	Opaque,
	Test, // découpe nette selon l'alpha (feuillages, grillages)
	Blend, // mélange (vitres, effets)
};

// Devine, d'après le nom du shader du moteur, comment l'alpha de la texture doit être
// utilisé. C'est une approximation en attendant de lire les shaders eux-mêmes
// (shaders.xr) : dans un shader opaque, l'alpha de la texture sert à autre chose (brillance).
inline AlphaMode guess_alpha_mode(const std::string &shader) {
	std::string s;
	s.reserve(shader.size());
	for (char c : shader) {
		s.push_back(c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c);
	}
	auto has = [&](const char *word) { return s.find(word) != std::string::npos; };

	// Les shaders propres à un niveau (« levels\... ») sont ceux du terrain : opaques, l'alpha de
	// la texture y sert de masque de mélange.
	if (s.rfind("levels\\", 0) == 0) {
		return AlphaMode::Opaque;
	}
	if (has("blend") || has("glass") || has("effects\\") || has("lightplane")) {
		return AlphaMode::Blend;
	}
	if (has("aref") || has("trans") || has("tree") || has("flora") || has("leaf") || has("kust") ||
			has("lod")) {
		return AlphaMode::Test;
	}
	return AlphaMode::Opaque;
}

} // namespace boulon
