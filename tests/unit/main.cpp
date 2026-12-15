#include <exception>

#include "test_framework.hpp"

int main() {
	using namespace boulon::test;

	int failed_cases = 0;
	for (const Case &c : registry()) {
		const int before = failures();
		try {
			c.run();
		} catch (const std::exception &e) {
			++failures();
			std::fprintf(stderr, "  ÉCHEC : exception inattendue : %s\n", e.what());
		}
		const bool ok = failures() == before;
		failed_cases += ok ? 0 : 1;
		std::printf("[%s] %s\n", ok ? " OK " : "FAIL", c.name);
	}

	std::printf("\n%zu test(s), %d en échec\n", registry().size(), failed_cases);
	return failed_cases == 0 ? 0 : 1;
}
