#pragma once

namespace boulon {

struct Vec3 {
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;

	friend constexpr bool operator==(const Vec3 &a, const Vec3 &b) {
		return a.x == b.x && a.y == b.y && a.z == b.z;
	}
	friend constexpr bool operator!=(const Vec3 &a, const Vec3 &b) {
		return !(a == b);
	}
};

// Changement de repère entre X-Ray et Godot.
//
// X-Ray utilise un repère main gauche, Godot un repère main droite ; les deux ont Y en
// haut. On passe de l'un à l'autre en inversant l'axe Z. C'est le seul endroit où cette
// conversion est écrite : tout le code d'import et d'export doit passer par ici.
//
// L'opération est sa propre inverse. Attention, elle inverse aussi l'orientation des
// triangles : l'ordre des sommets devra être retourné au même moment.
constexpr Vec3 flip_handedness(const Vec3 &v) {
	return { v.x, v.y, -v.z };
}

constexpr Vec3 xray_to_godot(const Vec3 &v) {
	return flip_handedness(v);
}

constexpr Vec3 godot_to_xray(const Vec3 &v) {
	return flip_handedness(v);
}

} // namespace boulon
