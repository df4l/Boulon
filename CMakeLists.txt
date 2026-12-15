cmake_minimum_required(VERSION 3.25)

project(
    Boulon
    VERSION 0.1.0
    DESCRIPTION "Éditeur de niveaux pour le moteur X-Ray (S.T.A.L.K.E.R. Shadow of Chernobyl), sous Godot 4"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BOULON_BUILD_TESTS "Compiler les tests unitaires" ON)
option(BOULON_BUILD_EXTENSION "Compiler la GDExtension (nécessite godot-cpp)" ON)

# Le code sans dépendance à Godot : formats, compilateurs, outils en ligne de commande.
add_subdirectory(extension/src/core)

# Outils en ligne de commande (exploration des formats, futurs compilateurs).
add_subdirectory(cli)

if(BOULON_BUILD_EXTENSION)
    # API de Godot 4.7, la version de l'éditeur que l'on cible.
    set(GODOTCPP_API_VERSION "4.7" CACHE STRING "Version de l'API GDExtension")
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/godot-cpp/CMakeLists.txt")
        message(FATAL_ERROR "godot-cpp est absent : lancez `git submodule update --init`.")
    endif()
    # SYSTEM : les avertissements des en-têtes de godot-cpp ne nous concernent pas.
    add_subdirectory(godot-cpp SYSTEM)
    add_subdirectory(extension)
endif()

if(BOULON_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests/unit)
    add_subdirectory(tests/local)
endif()
