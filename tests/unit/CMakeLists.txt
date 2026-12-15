# Tests unitaires de boulon-core. Ils n'ont besoin ni de Godot ni de fichiers du jeu.
add_executable(
    boulon-unit-tests
    main.cpp
    test_coords.cpp
    test_formats.cpp
    test_io.cpp
    test_version.cpp
    fixtures.hpp
    test_framework.hpp
)
target_link_libraries(boulon-unit-tests PRIVATE boulon-core)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(boulon-unit-tests PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Sous MinGW, on lie la bibliothèque standard en statique pour que l'exécutable tourne
# sous Windows sans les DLL de MinGW.
if(MINGW)
    target_link_options(boulon-unit-tests PRIVATE -static -static-libgcc -static-libstdc++)
endif()

add_test(NAME boulon-unit-tests COMMAND boulon-unit-tests)
