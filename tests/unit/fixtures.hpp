#pragma once

// Petits fichiers X-Ray synthétiques, écrits par nos soins, pour tester les lecteurs sans
// données du jeu. Leur structure suit docs/formats/.

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>

#include "core/io/chunks.hpp"
#include "core/io/writer.hpp"

namespace boulon::fixtures {

// Un dossier temporaire, supprimé à la destruction.
struct TempDir {
	std::filesystem::path path;

	TempDir() {
		static int counter = 0;
		path = std::filesystem::temp_directory_path() /
				("boulon-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "-" +
						std::to_string(++counter));
		std::filesystem::create_directories(path);
	}
	~TempDir() {
		std::error_code ec;
		std::filesystem::remove_all(path, ec);
	}
	std::string file(const std::string &name) const { return (path / name).u8string(); }
};

inline void write(const std::string &path, const Writer &w) {
	std::filesystem::create_directories(std::filesystem::u8path(path).parent_path());
	write_file(path, w.data());
}

// Un carré de 1 m sur 1 m posé à plat (y = 0), deux triangles, une surface texturée.
inline Bytes make_object(uint16_t version = 16) {
	Writer w;
	w.open_chunk(0x7777);

	w.open_chunk(0x0900);
	w.u16(version);
	w.close_chunk();

	w.open_chunk(0x0903);
	w.u32(0);
	w.close_chunk();

	w.open_chunk(0x0907); // surfaces
	w.u32(1);
	w.string_z("surf");
	w.string_z("def_shaders\\def_vertex");
	w.string_z("default");
	w.string_z("materials\\wood");
	w.string_z("Tex\\Wood");
	w.string_z("Texture");
	w.u32(1); // deux côtés
	w.u32(0x112);
	w.u32(1);
	w.close_chunk();

	w.open_chunk(0x0910); // maillages
	w.open_chunk(0);
	{
		w.open_chunk(0x1000);
		w.u16(0x11);
		w.close_chunk();
		w.open_chunk(0x1001);
		w.string_z("plan");
		w.close_chunk();
		w.open_chunk(0x1002);
		w.u8(1);
		w.close_chunk();
		w.open_chunk(0x1004);
		w.vec3({ 0, 0, 0 });
		w.vec3({ 1, 0, 1 });
		w.close_chunk();

		w.open_chunk(0x1005);
		w.u32(4);
		w.vec3({ 0, 0, 0 });
		w.vec3({ 0, 0, 1 });
		w.vec3({ 1, 0, 1 });
		w.vec3({ 1, 0, 0 });
		w.close_chunk();

		// Deux faces : (0, 1, 2) et (0, 2, 3). Chaque coin pointe vers la référence de
		// carte qui porte le même numéro que son sommet.
		w.open_chunk(0x1006);
		w.u32(2);
		for (uint32_t v : { 0u, 1u, 2u, 0u, 2u, 3u }) {
			w.u32(v);
			w.u32(v);
		}
		w.close_chunk();

		w.open_chunk(0x1013); // groupes de lissage
		w.u32(1);
		w.u32(1);
		w.close_chunk();

		w.open_chunk(0x1008); // références de cartes
		w.u32(4);
		for (uint32_t v = 0; v < 4; ++v) {
			w.u8(1);
			w.u32(0);
			w.u32(v);
		}
		w.close_chunk();

		w.open_chunk(0x1009); // faces par surface
		w.u16(1);
		w.string_z("surf");
		w.u32(2);
		w.u32(0);
		w.u32(1);
		w.close_chunk();

		w.open_chunk(0x1012); // cartes de sommets
		w.u32(1);
		w.string_z("Texture");
		w.u8(2);
		w.u8(0);
		w.u8(0);
		w.u32(4);
		const float uv[] = { 0, 0, 0, 1, 1, 1, 1, 0 };
		for (float f : uv) {
			w.f32(f);
		}
		for (uint32_t v = 0; v < 4; ++v) {
			w.u32(v);
		}
		w.close_chunk();
	}
	w.close_chunk();
	w.close_chunk();

	w.close_chunk();
	return w.take();
}

// Corps commun d'un élément de scène : drapeaux, nom, transformation.
inline void scene_item_header(Writer &w, uint32_t cls, const std::string &name, Vec3 pos, Vec3 rot) {
	w.open_chunk(0x7703);
	w.u32(cls);
	w.close_chunk();
	w.open_chunk(0x7777);
	w.open_chunk(0xF906);
	w.u32(2);
	w.close_chunk();
	w.open_chunk(0xF907);
	w.string_z(name);
	w.close_chunk();
	w.open_chunk(0xF903);
	w.vec3(pos);
	w.vec3(rot);
	w.vec3({ 1, 1, 1 });
	w.close_chunk();
}

// Une scène « test » : un objet (référence « props\box »), une lumière ponctuelle.
inline void write_scene(const TempDir &dir) {
	{
		Writer w;
		w.open_chunk(0x9DF3);
		w.u32(5);
		w.close_chunk();
		w.open_chunk(0x7711);
		w.open_chunk(0x7802);
		w.string_z("test");
		w.close_chunk();
		w.close_chunk();
		w.open_chunk(0x7709);
		w.vec3({ 1, 2, 3 });
		w.vec3({ 0, 0, 0 });
		w.close_chunk();
		write(dir.file("test.level"), w);
	}
	{
		Writer w;
		w.open_chunk(0x7000);
		for (int i = 0; i < 16; ++i) {
			w.u8(static_cast<uint8_t>(i));
		}
		w.close_chunk();
		w.open_chunk(0x8002);
		w.open_chunk(0x0002);
		w.u32(1);
		w.close_chunk();
		w.open_chunk(0x0003);
		w.open_chunk(0);
		scene_item_header(w, 2, "box_0000", { 1, 2, 3 }, { 0, 1.5707964f, 0 });
		w.open_chunk(0x0900);
		w.u16(0x11);
		w.close_chunk();
		w.open_chunk(0x0902);
		w.u32(0);
		w.u32(0);
		w.string_z("props\\box");
		w.close_chunk();
		w.close_chunk(); // 0x7777
		w.close_chunk(); // 0
		w.close_chunk(); // 0x0003
		w.close_chunk(); // 0x8002
		write(dir.file("test/scene_object.part"), w);
	}
	{
		Writer w;
		w.open_chunk(0x8003);
		w.open_chunk(0x0003);
		w.open_chunk(0);
		scene_item_header(w, 3, "lampe", { 0, 5, 0 }, { 0, 0, 0 });
		w.open_chunk(0xB442);
		w.u32(1);
		for (float f : { 1.0f, 0.5f, 0.25f, 0.0f, 2.0f, 12.0f, 1.0f, 0.1f, 0.2f, 0.5f, 0.0f }) {
			w.f32(f);
		}
		w.close_chunk();
		w.close_chunk(); // 0x7777
		w.close_chunk();
		w.close_chunk();
		w.close_chunk();
		write(dir.file("test/light.part"), w);
	}
}

// En-tête OGF : version 4, type, shader, boîte, sphère.
inline void ogf_header(Writer &w, uint8_t type, uint16_t shader) {
	w.open_chunk(1);
	w.u8(4);
	w.u8(type);
	w.u16(shader);
	w.vec3({ 0, 0, 0 });
	w.vec3({ 1, 1, 1 });
	w.vec3({ 0.5f, 0.5f, 0.5f });
	w.f32(1.0f);
	w.close_chunk();
}

inline void geometry_container(Writer &w, uint32_t vb, uint32_t vb_base, uint32_t vb_count, uint32_t ib,
		uint32_t ib_base, uint32_t ib_count) {
	w.open_chunk(21);
	for (uint32_t v : { vb, vb_base, vb_count, ib, ib_base, ib_count }) {
		w.u32(v);
	}
	w.close_chunk();
}

// Un niveau compilé minimal : trois visuels (normal, progressif, arbre) sur un triangle.
inline Bytes make_level() {
	Writer w;
	w.open_chunk(1);
	w.u16(14);
	w.u16(1);
	w.close_chunk();

	w.open_chunk(2);
	w.u32(2);
	w.string_z("");
	w.string_z("def_shaders\\def_vertex/tex\\wood,lmap#1_1,lmap#1_2");
	w.close_chunk();

	w.open_chunk(3);
	w.open_chunk(0); // normal
	ogf_header(w, 0, 1);
	geometry_container(w, 0, 0, 3, 0, 0, 3);
	w.close_chunk();
	w.open_chunk(1); // progressif : un seul niveau de détail, le triangle entier
	ogf_header(w, 2, 1);
	geometry_container(w, 0, 0, 3, 0, 0, 3);
	w.open_chunk(6);
	for (int i = 0; i < 4; ++i) {
		w.u32(0);
	}
	w.u32(1);
	w.u32(0);
	w.u16(1);
	w.u16(3);
	w.close_chunk();
	w.close_chunk();
	w.open_chunk(2); // arbre, déplacé de 10 m en X
	ogf_header(w, 7, 1);
	geometry_container(w, 1, 0, 3, 0, 0, 3);
	w.open_chunk(12);
	const float m[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 10, 0, 0, 1 };
	for (float f : m) {
		w.f32(f);
	}
	for (int i = 0; i < 10; ++i) {
		w.f32(0.0f); // couleurs (échelle, biais)
	}
	w.close_chunk();
	w.close_chunk();
	w.close_chunk();
	return w.take();
}

inline void vertex_element(Writer &w, uint16_t offset, uint8_t type, uint8_t usage, uint8_t index) {
	w.u16(0);
	w.u16(offset);
	w.u8(type);
	w.u8(0);
	w.u8(usage);
	w.u8(index);
}

inline void vertex_end(Writer &w) {
	w.u16(0xFF);
	w.u16(0);
	w.u8(17);
	w.u8(0);
	w.u8(0);
	w.u8(0);
}

// level.geom du niveau minimal. Tampon 0 : géométrie statique (UV compressées, plus une
// correction de 0,5 sur u). Tampon 1 : arbre (UV sur 16 bits / 2048).
inline Bytes make_geom() {
	Writer w;
	w.open_chunk(1);
	w.u16(14);
	w.u16(0);
	w.close_chunk();

	w.open_chunk(9);
	w.u32(2);
	vertex_element(w, 0, 2, 0, 0); // position
	vertex_element(w, 12, 4, 3, 0); // normale
	vertex_element(w, 16, 4, 6, 0); // tangente
	vertex_element(w, 20, 4, 7, 0); // binormale
	vertex_element(w, 24, 6, 5, 0); // UV de base
	vertex_element(w, 28, 6, 5, 1); // UV de la carte de lumière
	vertex_end(w);
	w.u32(3);
	const Vec3 pos[3] = { { 0, 0, 0 }, { 0, 0, 1 }, { 1, 0, 0 } };
	for (const Vec3 &p : pos) {
		w.vec3(p);
		w.u8(128); // normale (0, 1, 0) : B, G, R, A
		w.u8(255);
		w.u8(128);
		w.u8(255);
		w.u32(0x80000000u); // tangente, A = 128 : correction u = 128 / 255
		w.u32(0x00000000u); // binormale, A = 0
		w.s16(1024); // u = 1
		w.s16(2048); // v = 2
		w.s16(0);
		w.s16(0);
	}
	vertex_element(w, 0, 2, 0, 0);
	vertex_element(w, 12, 4, 3, 0);
	vertex_element(w, 16, 4, 6, 0);
	vertex_element(w, 20, 4, 7, 0);
	vertex_element(w, 24, 7, 5, 0);
	vertex_end(w);
	w.u32(3);
	for (const Vec3 &p : pos) {
		w.vec3(p);
		w.u8(128);
		w.u8(255);
		w.u8(128);
		w.u8(255);
		w.u32(0);
		w.u32(0);
		w.s16(2048); // u = 1
		w.s16(1024); // v = 0,5
		w.s16(0);
		w.s16(0);
	}
	w.close_chunk();

	w.open_chunk(10);
	w.u32(1);
	w.u32(3);
	w.u16(0);
	w.u16(1);
	w.u16(2);
	w.close_chunk();
	return w.take();
}

} // namespace boulon::fixtures
