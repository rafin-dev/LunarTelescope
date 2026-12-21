cmake_minimum_required(VERSION 4.0)
project(LT_HelloWorld)

add_executable(LT_HelloWorld main.cpp)

target_link_libraries(LT_HelloWorld PUBLIC LunarTelescope)

set_property(TARGET LT_HelloWorld PROPERTY CXX_STANDARD 23)

configure_file(
	"${CMAKE_CURRENT_SOURCE_DIR}/helloWorld.lua" 
	"${CMAKE_CURRENT_BINARY_DIR}" 
	COPYONLY
)