# Tests sur les fichiers du SDK et du jeu, fournis localement (variables BOULON_SDK et
# BOULON_GAMEDATA). Sans ces variables, ils sont ignorés : le CI les lance donc à vide.
add_executable(boulon-data-tests ../unit/main.cpp test_local_data.cpp)
target_link_libraries(boulon-data-tests PRIVATE boulon-core)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(boulon-data-tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
if(MINGW)
    target_link_options(boulon-data-tests PRIVATE -static -static-libgcc -static-libstdc++)
endif()

add_test(NAME boulon-data-tests COMMAND boulon-data-tests)
