# boulon-core : tout ce qui ne dépend pas de Godot. Les futurs compilateurs en ligne de
# commande (cli/) et la GDExtension s'appuient dessus.
add_library(boulon-core STATIC)

target_sources(
    boulon-core
    PRIVATE version.cpp
    PUBLIC FILE_SET HEADERS BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/.. FILES coords.hpp version.hpp
)

target_compile_definitions(boulon-core PRIVATE BOULON_VERSION_STRING="${PROJECT_VERSION}")

set_target_properties(
    boulon-core
    PROPERTIES
        POSITION_INDEPENDENT_CODE ON
        CXX_VISIBILITY_PRESET hidden
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(boulon-core PRIVATE -Wall -Wextra -Wpedantic)
endif()
