#include "core/io/chunks.hpp"

#include <cstdio>
#include <fstream>
#include <iterator>

#include "core/io/lzhuf.hpp"

namespace boulon {

std::vector<ChunkHeader> list_chunks(ByteView data) {
	std::vector<ChunkHeader> out;
	Reader r(data);
	while (r.remaining() >= 8) {
		const uint32_t raw_id = r.u32();
		uint32_t size = r.u32();
		if (size > r.remaining()) {
			size = static_cast<uint32_t>(r.remaining());
		}
		ChunkHeader h;
		h.id = raw_id & ~kChunkCompressed;
		h.compressed = (raw_id & kChunkCompressed) != 0;
		h.offset = r.tell();
		h.raw = r.bytes(size);
		out.push_back(h);
	}
	return out;
}

Chunk open_chunk(const ChunkHeader &header) {
	if (header.compressed) {
		return Chunk(header.id, lzhuf::decompress(header.raw));
	}
	return Chunk(header.id, header.raw);
}

std::optional<Chunk> find_chunk(ByteView data, uint32_t id) {
	for (const ChunkHeader &h : list_chunks(data)) {
		if (h.id == id) {
			if (h.raw.empty()) {
				return std::nullopt;
			}
			return open_chunk(h);
		}
	}
	return std::nullopt;
}

Chunk require_chunk(ByteView data, uint32_t id, const char *what) {
	std::optional<Chunk> c = find_chunk(data, id);
	if (!c) {
		char hex[16];
		std::snprintf(hex, sizeof(hex), "0x%X", id);
		throw FormatError(std::string("chunk ") + hex + " (" + what + ") absent");
	}
	return *c;
}

std::vector<Chunk> open_chunks(ByteView data) {
	std::vector<Chunk> out;
	for (const ChunkHeader &h : list_chunks(data)) {
		out.push_back(open_chunk(h));
	}
	return out;
}

Bytes read_file(const std::string &path) {
	std::ifstream f(path, std::ios::binary);
	if (!f) {
		throw FormatError("impossible d'ouvrir « " + path + " »");
	}
	Bytes data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
	if (f.bad()) {
		throw FormatError("erreur de lecture de « " + path + " »");
	}
	return data;
}

void write_file(const std::string &path, ByteView data) {
	std::ofstream f(path, std::ios::binary | std::ios::trunc);
	if (!f) {
		throw FormatError("impossible de créer « " + path + " »");
	}
	f.write(reinterpret_cast<const char *>(data.data), static_cast<std::streamsize>(data.size));
	if (!f) {
		throw FormatError("erreur d'écriture de « " + path + " »");
	}
}

} // namespace boulon
