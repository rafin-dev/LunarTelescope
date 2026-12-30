cmake_minimum_required(VERSION 4.0)
project(LT_LuaObjects)

add_executable(LT_LuaObjects main.cpp)

target_link_libraries(LT_LuaObjects PUBLIC LunarTelescope)

set_property(TARGET LT_LuaObjects PROPERTY CXX_STANDARD 23)

configure_file(
	"${CMAKE_CURRENT_SOURCE_DIR}/luaObjects.lua" 
	"${CMAKE_CURRENT_BINARY_DIR}" 
	COPYONLY
)