#include "core/io/lzhuf.hpp"

#include <algorithm>
#include <array>
#include <memory>

// Description de l'algorithme : docs/formats/chunks.md, section « Compression ».
//
// En résumé :
//  - une fenêtre glissante de 4096 octets, initialisée avec des espaces ;
//  - chaque symbole est soit un octet littéral (0 à 255), soit une longueur de répétition
//    (256 à 313, soit 3 à 60 octets) ;
//  - les symboles sont codés par un arbre de Huffman adaptatif, mis à jour après chaque
//    symbole ;
//  - une répétition est suivie de sa distance, sur 12 bits : les 6 bits de poids fort par un
//    code préfixe fixe de 3 à 8 bits, les 6 bits de poids faible tels quels.

namespace boulon::lzhuf {

namespace {

constexpr int kWindow = 4096; // taille de la fenêtre glissante
constexpr int kMaxMatch = 60; // longueur maximale d'une répétition
constexpr int kMinMatch = 3; // plus courte répétition codée comme telle
constexpr int kSymbols = 256 + kMaxMatch - kMinMatch + 1; // 314
constexpr int kNodes = 2 * kSymbols - 1; // 627 nœuds dans l'arbre
constexpr int kRoot = kNodes - 1;
constexpr unsigned kRebuildAt = 0x4000; // poids de la racine qui déclenche la reconstruction
constexpr int kWindowStart = kWindow - kMaxMatch; // position d'écriture initiale

// Code préfixe fixe des 6 bits de poids fort de la distance : combien de codes de chaque
// longueur (3 à 8 bits). Les codes sont attribués dans l'ordre, de façon canonique.
struct PositionCodes {
	std::array<uint8_t, 64> length{}; // longueur du code de la valeur v
	std::array<uint8_t, 64> code{}; // code de v, aligné à gauche sur 8 bits
	std::array<uint8_t, 256> value_of_byte{}; // décodage : valeur dont le code préfixe cet octet
	std::array<uint8_t, 256> length_of_byte{};

	PositionCodes() {
		constexpr int counts[] = { 1, 3, 8, 12, 24, 16 }; // pour 3, 4, 5, 6, 7, 8 bits
		int value = 0;
		unsigned next = 0;
		for (int i = 0; i < 6; ++i) {
			const int len = 3 + i;
			for (int n = 0; n < counts[i]; ++n, ++value) {
				length[value] = static_cast<uint8_t>(len);
				code[value] = static_cast<uint8_t>(next);
				const unsigned span = 1u << (8 - len);
				for (unsigned b = next; b < next + span; ++b) {
					value_of_byte[b] = static_cast<uint8_t>(value);
					length_of_byte[b] = static_cast<uint8_t>(len);
				}
				next += span;
			}
		}
	}
};

const PositionCodes &position_codes() {
	static const PositionCodes codes;
	return codes;
}

// Arbre de Huffman adaptatif. Les nœuds sont rangés par poids croissant ; les deux enfants
// d'un nœud interne occupent deux places consécutives (gauche à une place paire, droite à la
// suivante), si bien que le bit d'un nœud est la parité de sa place. Une feuille est notée
// par kNodes + symbole dans `child`.
class AdaptiveTree {
public:
	AdaptiveTree() {
		for (int s = 0; s < kSymbols; ++s) {
			weight_[s] = 1;
			child_[s] = kNodes + s;
			parent_[kNodes + s] = s;
		}
		for (int i = 0, n = kSymbols; n < kNodes; i += 2, ++n) {
			weight_[n] = weight_[i] + weight_[i + 1];
			child_[n] = i;
			parent_[i] = parent_[i + 1] = n;
		}
		weight_[kNodes] = 0xffff; // sentinelle, plus lourde que tout
		parent_[kRoot] = 0;
	}

	template <typename BitSource>
	int decode(BitSource &bits) {
		int n = child_[kRoot];
		while (n < kNodes) {
			n = child_[n + bits.bit()];
		}
		const int symbol = n - kNodes;
		update(symbol);
		return symbol;
	}

	template <typename BitSink>
	void encode(BitSink &out, int symbol) {
		// On remonte de la feuille à la racine en notant le bit de chaque nœud, puis on
		// écrit ces bits depuis la racine.
		uint32_t path = 0;
		int length = 0;
		for (int n = parent_[kNodes + symbol]; n != kRoot; n = parent_[n]) {
			path |= static_cast<uint32_t>(n & 1) << length;
			++length;
		}
		for (int i = length - 1; i >= 0; --i) {
			out.bit((path >> i) & 1);
		}
		update(symbol);
	}

private:
	void update(int symbol) {
		if (weight_[kRoot] == kRebuildAt) {
			rebuild();
		}
		int n = parent_[kNodes + symbol];
		do {
			const unsigned w = ++weight_[n];
			// Si le nœud dépasse son voisin, on l'échange avec le dernier nœud plus léger que
			// lui, pour garder les poids triés.
			if (w > weight_[n + 1]) {
				int m = n + 1;
				while (w > weight_[m + 1]) {
					++m;
				}
				weight_[n] = weight_[m];
				weight_[m] = w;

				const int a = child_[n];
				const int b = child_[m];
				set_parent_of(a, m);
				set_parent_of(b, n);
				child_[m] = a;
				child_[n] = b;
				n = m;
			}
			n = parent_[n];
		} while (n != 0);
	}

	// Rattache le contenu `c` (feuille ou paire d'enfants) au nœud `node`.
	void set_parent_of(int c, int node) {
		parent_[c] = node;
		if (c < kNodes) {
			parent_[c + 1] = node;
		}
	}

	// Divise les poids par deux (arrondi supérieur) et reconstruit l'arbre.
	void rebuild() {
		int leaves = 0;
		for (int n = 0; n < kNodes; ++n) {
			if (child_[n] >= kNodes) {
				weight_[leaves] = (weight_[n] + 1) / 2;
				child_[leaves] = child_[n];
				++leaves;
			}
		}
		for (int i = 0, n = kSymbols; n < kNodes; i += 2, ++n) {
			const unsigned w = weight_[i] + weight_[i + 1];
			int k = n - 1;
			while (w < weight_[k]) {
				--k;
			}
			++k;
			for (int m = n; m > k; --m) {
				weight_[m] = weight_[m - 1];
				child_[m] = child_[m - 1];
			}
			weight_[k] = w;
			child_[k] = i;
		}
		for (int n = 0; n < kNodes; ++n) {
			set_parent_of(child_[n], n);
		}
	}

	std::array<unsigned, kNodes + 1> weight_{};
	std::array<int, kNodes> child_{};
	std::array<int, kNodes + kSymbols> parent_{};
};

// Lecture bit à bit, bit de poids fort d'abord. Au-delà de la fin, on lit des zéros, comme
// le décodeur d'origine (le dernier octet est complété par des zéros).
class BitReader {
public:
	explicit BitReader(ByteView p_in) :
			in_(p_in) {}

	int bit() {
		if (bit_count_ == 0) {
			current_ = pos_ < in_.size ? in_.data[pos_] : 0;
			++pos_;
			bit_count_ = 8;
		}
		--bit_count_;
		return (current_ >> bit_count_) & 1;
	}
	unsigned bits(int count) {
		unsigned v = 0;
		for (int i = 0; i < count; ++i) {
			v = (v << 1) | static_cast<unsigned>(bit());
		}
		return v;
	}
	// Vrai si on a lu nettement plus loin que la fin : le flux est corrompu.
	bool overrun() const { return pos_ > in_.size + 8; }

private:
	ByteView in_;
	size_t pos_ = 0;
	unsigned current_ = 0;
	int bit_count_ = 0;
};

class BitWriter {
public:
	explicit BitWriter(Bytes &p_out) :
			out_(p_out) {}

	void bit(unsigned b) {
		current_ = static_cast<uint8_t>((current_ << 1) | (b & 1));
		if (++count_ == 8) {
			out_.push_back(current_);
			current_ = 0;
			count_ = 0;
		}
	}
	void bits(unsigned value, int count) {
		for (int i = count - 1; i >= 0; --i) {
			bit((value >> i) & 1);
		}
	}
	void flush() {
		while (count_ != 0) {
			bit(0);
		}
	}

private:
	Bytes &out_;
	uint8_t current_ = 0;
	int count_ = 0;
};

} // namespace

Bytes decompress(ByteView input) {
	Reader header(input);
	const uint32_t size = header.u32();
	// Un symbole fait au moins un bit et produit au plus kMaxMatch octets : une taille
	// annoncée au-delà trahit un flux corrompu.
	const uint64_t limit = (static_cast<uint64_t>(input.size) - 4) * 8 * kMaxMatch;
	if (size > limit) {
		throw FormatError("LZHUF : taille décompressée incohérente");
	}

	Bytes out;
	out.reserve(size);
	if (size == 0) {
		return out;
	}

	BitReader bits(input.sub(4, input.size - 4));
	auto tree = std::make_unique<AdaptiveTree>();
	const PositionCodes &pc = position_codes();

	std::array<uint8_t, kWindow> window;
	window.fill(' ');
	int w = kWindowStart;

	while (out.size() < size) {
		if (bits.overrun()) {
			throw FormatError("LZHUF : flux tronqué");
		}
		const int symbol = tree->decode(bits);
		if (symbol < 256) {
			out.push_back(static_cast<uint8_t>(symbol));
			window[w] = static_cast<uint8_t>(symbol);
			w = (w + 1) & (kWindow - 1);
			continue;
		}

		const unsigned first = bits.bits(8);
		const unsigned len = pc.length_of_byte[first];
		// Les 8 bits lus contiennent le code (len bits) et le début des 6 bits de poids faible.
		const unsigned low = ((first << (len - 2)) | bits.bits(static_cast<int>(len) - 2)) & 0x3f;
		const unsigned distance = (static_cast<unsigned>(pc.value_of_byte[first]) << 6) | low;

		int from = (w - static_cast<int>(distance) - 1) & (kWindow - 1);
		const int count = symbol - 256 + kMinMatch;
		for (int k = 0; k < count && out.size() < size; ++k) {
			const uint8_t b = window[from];
			from = (from + 1) & (kWindow - 1);
			out.push_back(b);
			window[w] = b;
			w = (w + 1) & (kWindow - 1);
		}
	}
	return out;
}

Bytes compress(ByteView input) {
	Bytes out;
	const uint32_t size = static_cast<uint32_t>(input.size);
	for (int i = 0; i < 4; ++i) {
		out.push_back(static_cast<uint8_t>(size >> (8 * i)));
	}
	if (input.size == 0) {
		return out;
	}

	BitWriter bits(out);
	auto tree = std::make_unique<AdaptiveTree>();
	const PositionCodes &pc = position_codes();

	// Recherche des répétitions par chaînes de hachage sur 3 octets, uniquement dans les
	// données déjà émises (pas dans les espaces initiaux de la fenêtre). Distance maximale
	// gardée sous la taille de la fenêtre, moins une répétition complète.
	constexpr size_t kMaxDistance = kWindow - kMaxMatch;
	constexpr int kHashBits = 14;
	constexpr int kMaxChain = 128;
	std::vector<int32_t> head(1u << kHashBits, -1);
	std::vector<int32_t> prev(input.size, -1);
	const uint8_t *data = input.data;
	auto hash = [&](size_t i) {
		return ((data[i] << 10) ^ (data[i + 1] << 5) ^ data[i + 2]) & ((1u << kHashBits) - 1);
	};
	auto insert = [&](size_t i) {
		if (i + kMinMatch <= input.size) {
			const unsigned h = hash(i);
			prev[i] = head[h];
			head[h] = static_cast<int32_t>(i);
		}
	};

	size_t pos = 0;
	while (pos < input.size) {
		size_t best_len = 0;
		size_t best_dist = 0;
		const size_t max_len = std::min<size_t>(kMaxMatch, input.size - pos);
		if (max_len >= static_cast<size_t>(kMinMatch)) {
			int chain = 0;
			for (int32_t cand = head[hash(pos)]; cand >= 0 && chain < kMaxChain; cand = prev[cand], ++chain) {
				const size_t dist = pos - static_cast<size_t>(cand);
				if (dist > kMaxDistance) {
					break;
				}
				size_t len = 0;
				while (len < max_len && data[cand + len] == data[pos + len]) {
					++len;
				}
				if (len > best_len) {
					best_len = len;
					best_dist = dist;
					if (len == max_len) {
						break;
					}
				}
			}
		}

		if (best_len >= static_cast<size_t>(kMinMatch)) {
			tree->encode(bits, static_cast<int>(256 + best_len - kMinMatch));
			const unsigned d = static_cast<unsigned>(best_dist - 1);
			const unsigned high = d >> 6;
			bits.bits(pc.code[high] >> (8 - pc.length[high]), pc.length[high]);
			bits.bits(d & 0x3f, 6);
			for (size_t k = 0; k < best_len; ++k) {
				insert(pos + k);
			}
			pos += best_len;
		} else {
			tree->encode(bits, data[pos]);
			insert(pos);
			++pos;
		}
	}
	bits.flush();
	return out;
}

} // namespace boulon::lzhuf
