#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/coords.hpp"

namespace boulon {

using Bytes = std::vector<uint8_t>;

// Erreur levée quand un fichier ne correspond pas au format attendu (fichier tronqué,
// version inconnue, chunk obligatoire absent…).
class FormatError : public std::runtime_error {
public:
	using std::runtime_error::runtime_error;
};

// Une vue sur des octets qui appartiennent à quelqu'un d'autre.
struct ByteView {
	const uint8_t *data = nullptr;
	size_t size = 0;

	ByteView() = default;
	ByteView(const uint8_t *p_data, size_t p_size) :
			data(p_data), size(p_size) {}
	ByteView(const Bytes &bytes) :
			data(bytes.data()), size(bytes.size()) {}

	bool empty() const { return size == 0; }
	ByteView sub(size_t offset, size_t length) const {
		if (offset > size || length > size - offset) {
			throw FormatError("lecture hors des limites");
		}
		return { data + offset, length };
	}
	Bytes to_bytes() const { return Bytes(data, data + size); }
};

// Lecture séquentielle de valeurs petit-boutistes, comme les écrit X-Ray. Toute lecture
// qui dépasse la fin lève FormatError : un fichier tronqué ne fait jamais planter.
class Reader {
public:
	explicit Reader(ByteView p_view) :
			view_(p_view) {}

	size_t tell() const { return pos_; }
	size_t size() const { return view_.size; }
	size_t remaining() const { return view_.size - pos_; }
	bool eof() const { return pos_ >= view_.size; }
	ByteView view() const { return view_; }

	void seek(size_t p_pos) {
		if (p_pos > view_.size) {
			throw FormatError("déplacement hors des limites");
		}
		pos_ = p_pos;
	}
	void skip(size_t count) { seek(pos_ + require(count)); }

	ByteView bytes(size_t count) {
		ByteView v = view_.sub(pos_, require(count));
		pos_ += count;
		return v;
	}
	void read(void *dest, size_t count) {
		std::memcpy(dest, bytes(count).data, count);
	}

	uint8_t u8() { return bytes(1).data[0]; }
	uint16_t u16() {
		const uint8_t *p = bytes(2).data;
		return static_cast<uint16_t>(p[0] | (p[1] << 8));
	}
	uint32_t u32() {
		const uint8_t *p = bytes(4).data;
		return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
				(static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
	}
	uint64_t u64() {
		const uint64_t lo = u32();
		const uint64_t hi = u32();
		return lo | (hi << 32);
	}
	int16_t s16() { return static_cast<int16_t>(u16()); }
	int32_t s32() { return static_cast<int32_t>(u32()); }
	float f32() {
		const uint32_t bits = u32();
		float f;
		std::memcpy(&f, &bits, sizeof(f));
		return f;
	}
	Vec3 vec3() {
		Vec3 v;
		v.x = f32();
		v.y = f32();
		v.z = f32();
		return v;
	}

	// Chaîne terminée par un zéro. Sans zéro final, on prend jusqu'à la fin.
	std::string string_z() {
		const uint8_t *start = view_.data + pos_;
		const size_t left = remaining();
		const void *zero = std::memchr(start, 0, left);
		const size_t len = zero ? static_cast<size_t>(static_cast<const uint8_t *>(zero) - start) : left;
		std::string s(reinterpret_cast<const char *>(start), len);
		pos_ += zero ? len + 1 : len;
		return s;
	}

	// Ligne terminée par CR LF (ou LF seul), comme l'écrit IWriter::w_string.
	std::string string_line() {
		std::string s;
		while (!eof()) {
			const char c = static_cast<char>(u8());
			if (c == '\n') {
				break;
			}
			if (c == '\r') {
				if (!eof() && view_.data[pos_] == '\n') {
					++pos_;
				}
				break;
			}
			s.push_back(c);
		}
		return s;
	}

private:
	size_t require(size_t count) const {
		if (count > remaining()) {
			throw FormatError("fin de données inattendue (" + std::to_string(count) + " octet(s) demandé(s), " +
					std::to_string(remaining()) + " restant(s))");
		}
		return count;
	}

	ByteView view_;
	size_t pos_ = 0;
};

} // namespace boulon
