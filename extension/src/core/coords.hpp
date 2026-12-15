#pragma once

#include <cmath>

namespace boulon {

struct Vec2 {
	float x = 0.0f;
	float y = 0.0f;

	friend constexpr bool operator==(const Vec2 &a, const Vec2 &b) {
		return a.x == b.x && a.y == b.y;
	}
};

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
	friend constexpr Vec3 operator+(const Vec3 &a, const Vec3 &b) {
		return { a.x + b.x, a.y + b.y, a.z + b.z };
	}
	friend constexpr Vec3 operator-(const Vec3 &a, const Vec3 &b) {
		return { a.x - b.x, a.y - b.y, a.z - b.z };
	}
	friend constexpr Vec3 operator*(const Vec3 &a, float s) {
		return { a.x * s, a.y * s, a.z * s };
	}
};

constexpr float dot(const Vec3 &a, const Vec3 &b) {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

constexpr Vec3 cross(const Vec3 &a, const Vec3 &b) {
	return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}

inline Vec3 normalized(const Vec3 &v) {
	const float len = std::sqrt(dot(v, v));
	return len > 1e-12f ? v * (1.0f / len) : Vec3{ 0.0f, 1.0f, 0.0f };
}

// Transformation affine dans la convention d'X-Ray : un point p devient
// p.x * i + p.y * j + p.z * k + c (i, j, k sont les lignes de la matrice 3x3).
struct Transform {
	Vec3 i{ 1.0f, 0.0f, 0.0f };
	Vec3 j{ 0.0f, 1.0f, 0.0f };
	Vec3 k{ 0.0f, 0.0f, 1.0f };
	Vec3 c{};

	constexpr Vec3 apply(const Vec3 &p) const {
		return i * p.x + j * p.y + k * p.z + c;
	}
	constexpr Vec3 apply_vector(const Vec3 &v) const {
		return i * v.x + j * v.y + k * v.z;
	}
};

// Rotation à partir des angles cap, tangage, roulis (radians), dans l'ordre et avec les
// signes du moteur. Voir docs/formats/scene.md.
inline Transform rotation_hpb(float h, float p, float b) {
	const float sh = std::sin(h), ch = std::cos(h);
	const float sp = std::sin(p), cp = std::cos(p);
	const float sb = std::sin(b), cb = std::cos(b);
	Transform t;
	t.i = { ch * cb - sp * sh * sb, -cp * sb, sp * ch * sb + sh * cb };
	t.j = { sp * sh * cb + ch * sb, cp * cb, sh * sb - sp * ch * cb };
	t.k = { -cp * sh, sp, cp * ch };
	return t;
}

// Transformation d'un objet de scène : échelle, puis rotation (angles X, Y, Z enregistrés
// par l'éditeur : cap = Y, tangage = X, roulis = Z), puis position. Vérifié en comparant
// les arbres d'une scène du SDK aux matrices des mêmes arbres dans le niveau compilé.
// Voir docs/formats/scene.md.
inline Transform object_transform(const Vec3 &position, const Vec3 &rotation, const Vec3 &scale) {
	Transform t = rotation_hpb(rotation.y, rotation.x, rotation.z);
	t.i = t.i * scale.x;
	t.j = t.j * scale.y;
	t.k = t.k * scale.z;
	t.c = position;
	return t;
}

// Changement de repère entre X-Ray et Godot.
//
// X-Ray utilise un repère main gauche, Godot un repère main droite ; les deux ont Y en
// haut. On passe de l'un à l'autre en inversant l'axe Z. C'est le seul endroit où cette
// conversion est écrite : tout le code d'import et d'export doit passer par ici.
//
// L'opération est sa propre inverse.
//
// Ordre des sommets des triangles : on le garde tel quel. Après l'inversion de Z, les
// faces avant d'X-Ray sont aussi des faces avant pour Godot. C'est vérifié par le rendu
// (terrain vu de dessus, murs à une seule face) ; le test d'aller-retour de J2 le fixera.
constexpr Vec3 flip_handedness(const Vec3 &v) {
	return { v.x, v.y, -v.z };
}

constexpr Vec3 xray_to_godot(const Vec3 &v) {
	return flip_handedness(v);
}

constexpr Vec3 godot_to_xray(const Vec3 &v) {
	return flip_handedness(v);
}

// Une transformation exprimée en X-Ray, réécrite pour agir sur des coordonnées Godot :
// S·M·S avec S = diag(1, 1, -1). Le résultat garde la convention de Transform : appliqué à
// un point Godot, il donne le point Godot transformé.
constexpr Transform xray_to_godot(const Transform &t) {
	Transform g;
	g.i = flip_handedness(t.i);
	g.j = flip_handedness(t.j);
	g.k = flip_handedness(t.k) * -1.0f;
	g.c = flip_handedness(t.c);
	return g;
}

} // namespace boulon
