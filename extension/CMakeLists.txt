# La GDExtension : le pont entre boulon-core et Godot.
add_library(boulon SHARED)

target_sources(
    boulon
    PRIVATE
        src/godot/boulon_api.cpp
        src/godot/boulon_api.hpp
        src/godot/register_types.cpp
        src/godot/register_types.hpp
        src/godot/xray_importer.cpp
        src/godot/xray_importer.hpp
)

target_include_directories(boulon PRIVATE src)
target_link_libraries(boulon PRIVATE boulon-core godot-cpp)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(boulon PRIVATE -Wall -Wextra)
endif()

get_target_property(GODOTCPP_SUFFIX godot-cpp GODOTCPP_SUFFIX)

# Les binaires vont directement dans l'addon du projet de développement, là où
# boulon.gdextension les cherche.
set(BOULON_ADDON_BIN_DIR "${PROJECT_SOURCE_DIR}/project/addons/boulon/bin")

# gersemi: off
set_target_properties(
    boulon
    PROPERTIES
        CXX_VISIBILITY_PRESET ${GODOTCPP_SYMBOL_VISIBILITY}
        VISIBILITY_INLINES_HIDDEN ON
        POSITION_INDEPENDENT_CODE ON
        BUILD_RPATH_USE_ORIGIN ON
        LINK_SEARCH_START_STATIC ON
        LINK_SEARCH_END_STATIC ON

        # L'expression génératrice évite que les générateurs multi-configuration ajoutent
        # un sous-dossier par configuration.
        LIBRARY_OUTPUT_DIRECTORY "$<1:${BOULON_ADDON_BIN_DIR}>"
        RUNTIME_OUTPUT_DIRECTORY "$<1:${BOULON_ADDON_BIN_DIR}>"

        PREFIX "lib"
        OUTPUT_NAME "boulon${GODOTCPP_SUFFIX}"
)
# gersemi: on
