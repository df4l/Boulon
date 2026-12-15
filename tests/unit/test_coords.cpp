#include "core/coords.hpp"
#include "test_framework.hpp"

using boulon::Vec3;

BOULON_TEST(xray_to_godot_inverse_z) {
	const Vec3 xray{ 1.5f, 2.0f, 3.25f };
	const Vec3 godot = boulon::xray_to_godot(xray);
	BOULON_CHECK(godot.x == 1.5f);
	BOULON_CHECK(godot.y == 2.0f);
	BOULON_CHECK(godot.z == -3.25f);
}

BOULON_TEST(aller_retour_identique) {
	const Vec3 v{ -7.0f, 0.5f, 12.0f };
	BOULON_CHECK(boulon::godot_to_xray(boulon::xray_to_godot(v)) == v);
	BOULON_CHECK(boulon::xray_to_godot(boulon::godot_to_xray(v)) == v);
}

BOULON_TEST(origine_inchangee) {
	BOULON_CHECK(boulon::xray_to_godot(Vec3{}) == Vec3{});
}

// La conversion est constexpr : elle doit aussi fonctionner à la compilation.
static_assert(boulon::xray_to_godot(Vec3{ 0.0f, 0.0f, 1.0f }) == Vec3{ 0.0f, 0.0f, -1.0f });
