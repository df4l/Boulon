# Compilation croisée vers Windows x86_64 avec MinGW-w64, depuis Linux.
#
# godot-cpp a besoin du modèle de threads POSIX (std::mutex, std::thread). Sur Debian et
# Ubuntu, c'est la variante `-posix` du compilateur ; sur Arch, le compilateur par défaut
# l'utilise déjà.
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

set(_boulon_mingw_prefix x86_64-w64-mingw32)

find_program(CMAKE_C_COMPILER NAMES ${_boulon_mingw_prefix}-gcc-posix ${_boulon_mingw_prefix}-gcc REQUIRED)
find_program(CMAKE_CXX_COMPILER NAMES ${_boulon_mingw_prefix}-g++-posix ${_boulon_mingw_prefix}-g++ REQUIRED)
find_program(CMAKE_RC_COMPILER NAMES ${_boulon_mingw_prefix}-windres windres)

set(CMAKE_FIND_ROOT_PATH /usr/${_boulon_mingw_prefix})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
