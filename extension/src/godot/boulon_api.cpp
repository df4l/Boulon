#include "godot/boulon_api.hpp"

#include <godot_cpp/core/class_db.hpp>

#include "core/coords.hpp"
#include "core/version.hpp"

using namespace godot;

namespace boulon {

namespace {

Vec3 to_core(const Vector3 &v) {
	return { static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z) };
}

Vector3 to_godot(const Vec3 &v) {
	return Vector3(v.x, v.y, v.z);
}

} // namespace

void BoulonAPI::_bind_methods() {
	ClassDB::bind_static_method("BoulonAPI", D_METHOD("get_version"), &BoulonAPI::get_version);
	ClassDB::bind_static_method("BoulonAPI", D_METHOD("xray_to_godot", "position"), &BoulonAPI::xray_to_godot);
	ClassDB::bind_static_method("BoulonAPI", D_METHOD("godot_to_xray", "position"), &BoulonAPI::godot_to_xray);
}

String BoulonAPI::get_version() {
	return String(boulon::version());
}

Vector3 BoulonAPI::xray_to_godot(const Vector3 &p_position) {
	return to_godot(boulon::xray_to_godot(to_core(p_position)));
}

Vector3 BoulonAPI::godot_to_xray(const Vector3 &p_position) {
	return to_godot(boulon::godot_to_xray(to_core(p_position)));
}

} // namespace boulon
