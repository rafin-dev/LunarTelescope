cmake_minimum_required(VERSION 4.0)
project(LT_ClassInLua)

add_executable(LT_ClassInLua main.cpp)

target_link_libraries(LT_ClassInLua PUBLIC LunarTelescope)

set_property(TARGET LT_ClassInLua PROPERTY CXX_STANDARD 23)

configure_file(
	"${CMAKE_CURRENT_SOURCE_DIR}/classInLua.lua" 
	"${CMAKE_CURRENT_BINARY_DIR}" 
	COPYONLY
)