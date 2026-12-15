# boulon-core : tout ce qui ne dépend pas de Godot. Les futurs compilateurs en ligne de
# commande (cli/) et la GDExtension s'appuient dessus.
add_library(boulon-core STATIC)

target_sources(
    boulon-core
    PRIVATE
        version.cpp
        file_index.cpp
        io/chunks.cpp
        io/lzhuf.cpp
        formats/object.cpp
        formats/scene.cpp
        formats/level.cpp
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/..
        FILES
            coords.hpp
            version.hpp
            io/reader.hpp
            io/chunks.hpp
            io/lzhuf.hpp
            mesh.hpp
            materials.hpp
            file_index.hpp
            io/writer.hpp
            formats/object.hpp
            formats/scene.hpp
            formats/level.hpp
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
