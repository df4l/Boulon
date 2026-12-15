#include "core/file_index.hpp"

#include <filesystem>

namespace boulon {

void FileIndex::set_roots(std::vector<std::string> p_roots) {
	roots_ = std::move(p_roots);
	built_ = false;
	entries_.clear();
}

std::string FileIndex::normalize(const std::string &path) {
	std::string out;
	out.reserve(path.size());
	for (char c : path) {
		if (c == '\\') {
			c = '/';
		} else if (c >= 'A' && c <= 'Z') {
			c = static_cast<char>(c - 'A' + 'a');
		}
		if (c == '/' && (out.empty() || out.back() == '/')) {
			continue; // pas de « / » au début ni de « // »
		}
		out.push_back(c);
	}
	return out;
}

void FileIndex::build() {
	namespace fs = std::filesystem;
	entries_.assign(roots_.size(), {});
	for (size_t r = 0; r < roots_.size(); ++r) {
		const fs::path root(fs::u8path(roots_[r]));
		std::error_code ec;
		if (!fs::is_directory(root, ec)) {
			continue;
		}
		fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec);
		for (; !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
			if (!it->is_regular_file(ec)) {
				continue;
			}
			const std::string rel = fs::relative(it->path(), root, ec).generic_u8string();
			if (!ec) {
				entries_[r].emplace(normalize(rel), it->path().u8string());
			}
		}
	}
	built_ = true;
}

std::string FileIndex::find(const std::string &relative) {
	if (!built_) {
		build();
	}
	const std::string key = normalize(relative);
	for (const auto &table : entries_) {
		auto it = table.find(key);
		if (it != table.end()) {
			return it->second;
		}
	}
	return {};
}

} // namespace boulon
