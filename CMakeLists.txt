cmake_minimum_required(VERSION 4.0)
project(LunarTelescope)

list(APPEND CMAKE_MODULE_PATH "cmake")
include(cmake/Lua.cmake)

add_subdirectory(src)
add_subdirectory(examples)
set_property(TARGET LunarTelescope PROPERTY C_STANDARD C99)