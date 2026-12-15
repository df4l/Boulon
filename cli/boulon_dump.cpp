// boulon-dump : affiche l'arbre des chunks d'un fichier X-Ray. Sert à explorer et à
// documenter les formats.
//
//   boulon-dump <fichier> [profondeur] [octets affichés par chunk]

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "core/io/chunks.hpp"

using namespace boulon;

namespace {

size_t g_preview = 32;

// Vrai si les octets forment exactement une suite de chunks plausible.
bool looks_like_chunks(ByteView data) {
	if (data.size < 8) {
		return false;
	}
	Reader r(data);
	int count = 0;
	while (r.remaining() >= 8) {
		const uint32_t id = r.u32() & ~kChunkCompressed;
		const uint32_t size = r.u32();
		if (size > r.remaining() || id > 0x10000) {
			return false;
		}
		r.skip(size);
		++count;
	}
	return r.remaining() == 0 && count > 0;
}

void preview(ByteView data, int indent) {
	const size_t n = data.size < g_preview ? data.size : g_preview;
	std::printf("%*s", indent, "");
	for (size_t i = 0; i < n; ++i) {
		std::printf("%02x ", data.data[i]);
	}
	std::printf(" |");
	for (size_t i = 0; i < n; ++i) {
		const int c = data.data[i];
		std::putchar(std::isprint(c) ? c : '.');
	}
	std::printf("|\n");
}

void dump(ByteView data, int depth, int max_depth) {
	for (const ChunkHeader &h : list_chunks(data)) {
		Chunk c = open_chunk(h);
		std::printf("%*s0x%04X%s  %zu octets\n", depth * 2, "", h.id, h.compressed ? " (LZHUF)" : "", c.size());
		if (depth + 1 < max_depth && looks_like_chunks(c.data())) {
			dump(c.data(), depth + 1, max_depth);
		} else {
			preview(c.data(), depth * 2 + 4);
		}
	}
}

} // namespace

int main(int argc, char **argv) {
	if (argc < 2) {
		std::fprintf(stderr, "usage : boulon-dump <fichier> [profondeur] [octets]\n");
		return 2;
	}
	const int max_depth = argc > 2 ? std::atoi(argv[2]) : 4;
	if (argc > 3) {
		g_preview = static_cast<size_t>(std::atoi(argv[3]));
	}
	try {
		const Bytes data = read_file(argv[1]);
		dump(data, 0, max_depth);
	} catch (const FormatError &e) {
		std::fprintf(stderr, "erreur : %s\n", e.what());
		return 1;
	}
	return 0;
}
