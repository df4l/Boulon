#include "core/version.hpp"
#include "test_framework.hpp"

#include <cstring>

BOULON_TEST(version_au_format_semver) {
	const char *v = boulon::version();
	BOULON_CHECK(v != nullptr);
	if (v == nullptr) {
		return;
	}
	int dots = 0;
	bool only_digits_and_dots = std::strlen(v) > 0;
	for (const char *p = v; *p; ++p) {
		if (*p == '.') {
			++dots;
		} else if (*p < '0' || *p > '9') {
			only_digits_and_dots = false;
		}
	}
	BOULON_CHECK(dots == 2);
	BOULON_CHECK(only_digits_and_dots);
}
