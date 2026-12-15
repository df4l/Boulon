#pragma once

// Un mini cadre de tests, pour ne dépendre d'aucune bibliothèque externe.
//
//   BOULON_TEST(nom) { BOULON_CHECK(condition); }

#include <cstdio>
#include <vector>

namespace boulon::test {

struct Case {
	const char *name;
	void (*run)();
};

inline std::vector<Case> &registry() {
	static std::vector<Case> cases;
	return cases;
}

inline int &failures() {
	static int count = 0;
	return count;
}

struct Registrar {
	Registrar(const char *name, void (*run)()) {
		registry().push_back({ name, run });
	}
};

inline void check(bool ok, const char *expr, const char *file, int line) {
	if (!ok) {
		++failures();
		std::fprintf(stderr, "  ÉCHEC %s:%d : %s\n", file, line, expr);
	}
}

} // namespace boulon::test

#define BOULON_TEST(name)                                                         \
	static void boulon_test_##name();                                             \
	static const ::boulon::test::Registrar boulon_registrar_##name(#name, &boulon_test_##name); \
	static void boulon_test_##name()

#define BOULON_CHECK(expr) ::boulon::test::check(static_cast<bool>(expr), #expr, __FILE__, __LINE__)
