cmake_minimum_required(VERSION 4.0)
project(LT_UsingLT)

add_executable(LT_UsingLT main.cpp)

target_link_libraries(LT_UsingLT PUBLIC LunarTelescope)

set_property(TARGET LT_UsingLT PROPERTY CXX_STANDARD 23)

configure_file(
	"${CMAKE_CURRENT_SOURCE_DIR}/UsingLT.lua" 
	"${CMAKE_CURRENT_BINARY_DIR}" 
	COPYONLY
)