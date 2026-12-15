#pragma once

// Un mini cadre de tests, pour ne dépendre d'aucune bibliothèque externe.
//
//   BOULON_TEST(nom) { BOULON_CHECK(condition); }

#include <cmath>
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

// Vérifie que l'expression lève une exception du type donné.
#define BOULON_CHECK_THROWS(expr, type)                                                          \
	do {                                                                                         \
		bool boulon_thrown = false;                                                              \
		try {                                                                                    \
			(void)(expr);                                                                        \
		} catch (const type &) {                                                                 \
			boulon_thrown = true;                                                                \
		}                                                                                        \
		::boulon::test::check(boulon_thrown, #expr " lève " #type, __FILE__, __LINE__);          \
	} while (false)

// Comparaison de flottants à une tolérance près.
#define BOULON_CHECK_NEAR(a, b, eps) BOULON_CHECK(std::fabs(static_cast<double>(a) - static_cast<double>(b)) <= (eps))
