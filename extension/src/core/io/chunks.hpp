#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "core/io/reader.hpp"

namespace boulon {

// Les fichiers X-Ray sont des suites de chunks : u32 identifiant, u32 taille, puis les
// données. Le bit 31 de l'identifiant indique des données compressées en LZHUF. Un chunk
// peut lui-même contenir des chunks. Voir docs/formats/chunks.md.
constexpr uint32_t kChunkCompressed = 0x80000000u;

// Le contenu d'un chunk : une vue sur les octets du fichier, ou, si le chunk était
// compressé, une copie décompressée que l'objet possède.
class Chunk {
public:
	Chunk() = default;
	Chunk(uint32_t p_id, ByteView p_view) :
			id_(p_id), view_(p_view) {}
	Chunk(uint32_t p_id, Bytes p_owned) :
			id_(p_id), owned_(std::make_shared<Bytes>(std::move(p_owned))), view_(*owned_) {}

	uint32_t id() const { return id_; }
	ByteView data() const { return view_; }
	size_t size() const { return view_.size; }
	Reader reader() const { return Reader(view_); }

private:
	uint32_t id_ = 0;
	std::shared_ptr<Bytes> owned_;
	ByteView view_;
};

// En-tête d'un chunk tel qu'il apparaît dans le fichier.
struct ChunkHeader {
	uint32_t id = 0; // sans le bit de compression
	bool compressed = false;
	size_t offset = 0; // début des données, relatif à la vue parcourue
	ByteView raw; // données brutes (compressées le cas échéant)
};

// Parcourt les chunks d'une suite. Un dernier chunk dont la taille dépasse la fin est
// tronqué à ce qui reste, comme le tolère le moteur ; des octets résiduels (moins de
// 8) sont ignorés.
std::vector<ChunkHeader> list_chunks(ByteView data);

// Ouvre un chunk : décompresse si nécessaire.
Chunk open_chunk(const ChunkHeader &header);

// Premier chunk portant cet identifiant, ou rien. Comme dans le moteur, un chunk vide
// compte comme absent.
std::optional<Chunk> find_chunk(ByteView data, uint32_t id);

// Comme find_chunk, mais lève FormatError si le chunk manque. `what` sert au message.
Chunk require_chunk(ByteView data, uint32_t id, const char *what);

// Tous les chunks, ouverts, dans l'ordre du fichier.
std::vector<Chunk> open_chunks(ByteView data);

// Lit un fichier entier. Lève FormatError si le fichier est illisible.
Bytes read_file(const std::string &path);

// Écrit un fichier entier. Lève FormatError en cas d'échec.
void write_file(const std::string &path, ByteView data);

} // namespace boulon
