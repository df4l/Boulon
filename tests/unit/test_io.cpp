#include <random>

#include "core/io/chunks.hpp"
#include "core/io/lzhuf.hpp"
#include "core/io/writer.hpp"
#include "test_framework.hpp"

using namespace boulon;

namespace {

bool round_trip(const Bytes &input) {
	const Bytes packed = lzhuf::compress(input);
	return lzhuf::decompress(packed) == input;
}

} // namespace

BOULON_TEST(lzhuf_aller_retour) {
	BOULON_CHECK(round_trip({}));
	BOULON_CHECK(round_trip({ 'a' }));
	const std::string text = "chunk chunk chunk : le moteur X-Ray compresse certains chunks.";
	BOULON_CHECK(round_trip(Bytes(text.begin(), text.end())));

	// Assez de symboles pour que l'arbre de Huffman soit reconstruit plusieurs fois.
	std::mt19937 rng(1234);
	Bytes mixed(150000);
	for (uint8_t &b : mixed) {
		b = static_cast<uint8_t>(rng() % 5 == 0 ? rng() : 'a' + rng() % 3);
	}
	BOULON_CHECK(round_trip(mixed));
	BOULON_CHECK(round_trip(Bytes(70000, 0)));
	Bytes noise(20000);
	for (uint8_t &b : noise) {
		b = static_cast<uint8_t>(rng());
	}
	BOULON_CHECK(round_trip(noise));
}

BOULON_TEST(lzhuf_compresse_vraiment) {
	const Bytes zeros(10000, 0);
	BOULON_CHECK(lzhuf::compress(zeros).size() < 400);
}

// Flux produit par l'implémentation de référence de l'algorithme (celle du moteur) : notre
// décodeur doit le relire à l'identique.
BOULON_TEST(lzhuf_vecteur_de_reference) {
	const std::string expected = "Boulon : vecteur de test LZHUF. Boulon : vecteur de test LZHUF. abcabcabcabc 0123456789";
	const Bytes packed = { 0x57, 0x00, 0x00, 0x00, 0xe7, 0x7e, 0xc0, 0x7f, 0x18, 0x9f, 0xad, 0x67, 0x1b, 0x00,
		0x0b, 0xe3, 0xef, 0x00, 0xbd, 0xc3, 0xff, 0x5b, 0xf8, 0x5a, 0xb9, 0x77, 0x6f, 0xff, 0x56, 0xbe, 0xc7, 0x9b,
		0xa9, 0xe1, 0xe9, 0x6e, 0xaf, 0x41, 0xff, 0x6f, 0xba, 0xf2, 0x48, 0x05, 0x4e, 0xf3, 0x7b, 0xbe, 0xdf, 0xf0,
		0x38, 0x3c, 0x2e, 0x1f, 0x13, 0x8a };
	const Bytes out = lzhuf::decompress(packed);
	BOULON_CHECK(std::string(out.begin(), out.end()) == expected);
}

BOULON_TEST(lzhuf_flux_invalides) {
	BOULON_CHECK_THROWS(lzhuf::decompress(Bytes{ 1, 2 }), FormatError);
	// Taille annoncée démesurée pour quelques octets.
	BOULON_CHECK_THROWS(lzhuf::decompress(Bytes{ 0xff, 0xff, 0xff, 0x7f, 0x12, 0x34 }), FormatError);
}

BOULON_TEST(reader_bornes) {
	const Bytes data = { 1, 0, 0, 0, 'a', 'b', 0, 'c' };
	Reader r(data);
	BOULON_CHECK(r.u32() == 1);
	BOULON_CHECK(r.string_z() == "ab");
	BOULON_CHECK(r.string_z() == "c"); // sans zéro final : jusqu'à la fin
	BOULON_CHECK(r.eof());
	BOULON_CHECK_THROWS(r.u8(), FormatError);
}

BOULON_TEST(chunks_imbriques_et_compresses) {
	Writer inner;
	inner.open_chunk(0x10);
	inner.u32(42);
	inner.close_chunk();

	Writer w;
	w.open_chunk(1);
	w.bytes(inner.data());
	w.close_chunk();
	const Bytes packed = lzhuf::compress(inner.data());
	w.chunk(2 | kChunkCompressed, packed);
	w.open_chunk(3); // vide : compte comme absent
	w.close_chunk();

	const std::vector<ChunkHeader> list = list_chunks(w.data());
	BOULON_CHECK(list.size() == 3);
	BOULON_CHECK(list[1].id == 2 && list[1].compressed);

	const auto c1 = find_chunk(w.data(), 1);
	const auto c2 = find_chunk(w.data(), 2);
	BOULON_CHECK(c1 && c2);
	if (c1 && c2) {
		BOULON_CHECK(c2->data().to_bytes() == inner.data());
		BOULON_CHECK(require_chunk(c1->data(), 0x10, "test").reader().u32() == 42);
	}
	BOULON_CHECK(!find_chunk(w.data(), 3));
	BOULON_CHECK(!find_chunk(w.data(), 4));
	BOULON_CHECK_THROWS(require_chunk(w.data(), 4, "absent"), FormatError);
}

BOULON_TEST(chunk_final_tronque) {
	Writer w;
	w.u32(7);
	w.u32(100); // annonce 100 octets, n'en contient que 3
	w.u8(1);
	w.u8(2);
	w.u8(3);
	const std::vector<ChunkHeader> list = list_chunks(w.data());
	BOULON_CHECK(list.size() == 1 && list[0].raw.size == 3);
}
