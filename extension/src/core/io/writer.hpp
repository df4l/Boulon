#pragma once

#include <cstring>
#include <string>
#include <vector>

#include "core/io/reader.hpp"

namespace boulon {

// Écriture de valeurs petit-boutistes et de chunks imbriqués, à l'inverse de Reader.
//
//   Writer w;
//   w.open_chunk(0x7777);
//   w.u16(16);
//   w.close_chunk();
class Writer {
public:
	const Bytes &data() const { return data_; }
	Bytes take() { return std::move(data_); }
	size_t size() const { return data_.size(); }

	void bytes(const void *src, size_t count) {
		const uint8_t *p = static_cast<const uint8_t *>(src);
		data_.insert(data_.end(), p, p + count);
	}
	void bytes(ByteView v) { bytes(v.data, v.size); }

	void u8(uint8_t v) { data_.push_back(v); }
	void u16(uint16_t v) {
		u8(static_cast<uint8_t>(v));
		u8(static_cast<uint8_t>(v >> 8));
	}
	void u32(uint32_t v) {
		u16(static_cast<uint16_t>(v));
		u16(static_cast<uint16_t>(v >> 16));
	}
	void s16(int16_t v) { u16(static_cast<uint16_t>(v)); }
	void f32(float f) {
		uint32_t bits;
		std::memcpy(&bits, &f, sizeof(bits));
		u32(bits);
	}
	void vec3(const Vec3 &v) {
		f32(v.x);
		f32(v.y);
		f32(v.z);
	}
	void string_z(const std::string &s) {
		bytes(s.data(), s.size());
		u8(0);
	}

	// Ouvre un chunk : la taille est écrite à la fermeture. Les chunks s'imbriquent.
	void open_chunk(uint32_t id) {
		u32(id);
		open_.push_back(data_.size());
		u32(0);
	}
	void close_chunk() {
		const size_t at = open_.back();
		open_.pop_back();
		const uint32_t size = static_cast<uint32_t>(data_.size() - at - 4);
		for (int i = 0; i < 4; ++i) {
			data_[at + i] = static_cast<uint8_t>(size >> (8 * i));
		}
	}
	// Un chunk complet d'un coup.
	void chunk(uint32_t id, ByteView content) {
		open_chunk(id);
		bytes(content);
		close_chunk();
	}

private:
	Bytes data_;
	std::vector<size_t> open_;
};

} // namespace boulon
