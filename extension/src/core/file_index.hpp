#pragma once

#include <string>
#include <unordered_map>
#include <vector>

namespace boulon {

// Retrouve des fichiers d'après les chemins écrits dans les données du jeu.
//
// Les données de X-Ray viennent de Windows : séparateur « \ » et casse libre (une surface
// peut demander « trees\trees_VetkaGreen1 » pour le fichier trees_vetkagreen1.dds). Sous
// Linux, il faut donc chercher sans tenir compte de la casse. L'index parcourt chaque
// dossier racine une seule fois, à la première recherche.
class FileIndex {
public:
	FileIndex() = default;
	explicit FileIndex(std::vector<std::string> p_roots) :
			roots_(std::move(p_roots)) {}

	void set_roots(std::vector<std::string> p_roots);
	const std::vector<std::string> &roots() const { return roots_; }

	// Chemin réel de `relative` (ex. « trees\trees_fuflo.dds ») dans la première racine qui
	// le contient, ou chaîne vide.
	std::string find(const std::string &relative);

	// Forme de recherche d'un chemin : « / » comme séparateur, minuscules ASCII, sans
	// « / » au début.
	static std::string normalize(const std::string &path);

private:
	void build();

	std::vector<std::string> roots_;
	bool built_ = false;
	std::vector<std::unordered_map<std::string, std::string>> entries_; // une table par racine
};

} // namespace boulon
