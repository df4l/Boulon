class_name XRayTestWriter
extends RefCounted
## Écrit de petits fichiers X-Ray synthétiques pour les tests (même contenu que
## tests/unit/fixtures.hpp, en plus court). Structure : docs/formats/.

var buffer := StreamPeerBuffer.new() # petit-boutiste par défaut
var _open: Array[int] = []


func open_chunk(id: int) -> void:
	buffer.put_u32(id)
	_open.push_back(buffer.get_position())
	buffer.put_u32(0)


func close_chunk() -> void:
	var at: int = _open.pop_back()
	var end := buffer.get_position()
	buffer.seek(at)
	buffer.put_u32(end - at - 4)
	buffer.seek(end)


func string_z(s: String) -> void:
	buffer.put_data(s.to_utf8_buffer())
	buffer.put_u8(0)


func vec3(x: float, y: float, z: float) -> void:
	buffer.put_float(x)
	buffer.put_float(y)
	buffer.put_float(z)


func u32_chunk(id: int, value: int) -> void:
	open_chunk(id)
	buffer.put_u32(value)
	close_chunk()


func save(path: String) -> void:
	DirAccess.make_dir_recursive_absolute(path.get_base_dir())
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_buffer(buffer.data_array)
	f.close()


## Un carré à plat (y = 0) de deux triangles, texture « tex\absente ».
static func object_file(path: String) -> void:
	var w := XRayTestWriter.new()
	w.open_chunk(0x7777)
	w.open_chunk(0x0900); w.buffer.put_u16(16); w.close_chunk()
	w.open_chunk(0x0907)
	w.buffer.put_u32(1)
	for s in ["surf", "def_shaders\\def_vertex", "default", "materials\\wood", "tex\\absente", "Texture"]:
		w.string_z(s)
	w.buffer.put_u32(1); w.buffer.put_u32(0x112); w.buffer.put_u32(1)
	w.close_chunk()
	w.open_chunk(0x0910)
	w.open_chunk(0)
	w.open_chunk(0x1000); w.buffer.put_u16(0x11); w.close_chunk()
	w.open_chunk(0x1005)
	w.buffer.put_u32(4)
	w.vec3(0, 0, 0); w.vec3(0, 0, 1); w.vec3(1, 0, 1); w.vec3(1, 0, 0)
	w.close_chunk()
	w.open_chunk(0x1006)
	w.buffer.put_u32(2)
	for v in [0, 1, 2, 0, 2, 3]:
		w.buffer.put_u32(v); w.buffer.put_u32(v)
	w.close_chunk()
	w.open_chunk(0x1008)
	w.buffer.put_u32(4)
	for v in 4:
		w.buffer.put_u8(1); w.buffer.put_u32(0); w.buffer.put_u32(v)
	w.close_chunk()
	w.open_chunk(0x1009)
	w.buffer.put_u16(1); w.string_z("surf"); w.buffer.put_u32(2); w.buffer.put_u32(0); w.buffer.put_u32(1)
	w.close_chunk()
	w.open_chunk(0x1012)
	w.buffer.put_u32(1); w.string_z("Texture"); w.buffer.put_u8(2); w.buffer.put_u8(0); w.buffer.put_u8(0)
	w.buffer.put_u32(4)
	for f in [0, 0, 0, 1, 1, 1, 1, 0]:
		w.buffer.put_float(f)
	for v in 4:
		w.buffer.put_u32(v)
	w.close_chunk()
	w.close_chunk()
	w.close_chunk()
	w.close_chunk()
	w.save(path)


## Une scène avec un objet « props\box » en (1, 2, 3), tourné d'un quart de tour de cap.
static func scene_files(level_path: String) -> void:
	var w := XRayTestWriter.new()
	w.u32_chunk(0x9DF3, 5)
	w.open_chunk(0x7711); w.open_chunk(0x7802); w.string_z("test"); w.close_chunk(); w.close_chunk()
	w.save(level_path)

	var p := XRayTestWriter.new()
	p.open_chunk(0x8002)
	p.u32_chunk(0x0002, 1)
	p.open_chunk(0x0003)
	p.open_chunk(0)
	p.u32_chunk(0x7703, 2)
	p.open_chunk(0x7777)
	p.open_chunk(0xF907); p.string_z("box_0000"); p.close_chunk()
	p.open_chunk(0xF903); p.vec3(1, 2, 3); p.vec3(0, PI / 2, 0); p.vec3(1, 1, 1); p.close_chunk()
	p.open_chunk(0x0902); p.buffer.put_u32(0); p.buffer.put_u32(0); p.string_z("props\\box"); p.close_chunk()
	p.close_chunk()
	p.close_chunk()
	p.close_chunk()
	p.close_chunk()
	p.save(level_path.get_basename() + "/scene_object.part")


## Un niveau compilé d'un triangle (level et level.geom dans `dir`).
static func level_files(dir: String) -> void:
	var w := XRayTestWriter.new()
	w.open_chunk(1); w.buffer.put_u16(14); w.buffer.put_u16(1); w.close_chunk()
	w.open_chunk(2)
	w.buffer.put_u32(2); w.string_z(""); w.string_z("def_shaders\\def_vertex/tex\\absente,lmap#1_1")
	w.close_chunk()
	w.open_chunk(3)
	w.open_chunk(0)
	w.open_chunk(1)
	w.buffer.put_u8(4); w.buffer.put_u8(0); w.buffer.put_u16(1)
	for i in 10:
		w.buffer.put_float(0)
	w.close_chunk()
	w.open_chunk(21)
	for v in [0, 0, 3, 0, 0, 3]:
		w.buffer.put_u32(v)
	w.close_chunk()
	w.close_chunk()
	w.close_chunk()
	w.save(dir + "/level")

	var g := XRayTestWriter.new()
	g.open_chunk(9)
	g.buffer.put_u32(1)
	for e in [[0, 2, 0], [12, 4, 3], [16, 1, 5]]: # position (FLOAT3), normale (COLOR), UV (FLOAT2)
		g.buffer.put_u16(0); g.buffer.put_u16(e[0]); g.buffer.put_u8(e[1]); g.buffer.put_u8(0)
		g.buffer.put_u8(e[2]); g.buffer.put_u8(0)
	g.buffer.put_u16(0xFF); g.buffer.put_u16(0); g.buffer.put_u8(17); g.buffer.put_u8(0)
	g.buffer.put_u8(0); g.buffer.put_u8(0)
	g.buffer.put_u32(3)
	for p in [Vector3(0, 0, 0), Vector3(0, 0, 1), Vector3(1, 0, 0)]:
		g.vec3(p.x, p.y, p.z)
		g.buffer.put_u8(128); g.buffer.put_u8(255); g.buffer.put_u8(128); g.buffer.put_u8(255)
		g.buffer.put_float(p.x); g.buffer.put_float(p.z)
	g.close_chunk()
	g.open_chunk(10)
	g.buffer.put_u32(1); g.buffer.put_u32(3); g.buffer.put_u16(0); g.buffer.put_u16(1); g.buffer.put_u16(2)
	g.close_chunk()
	g.save(dir + "/level.geom")
