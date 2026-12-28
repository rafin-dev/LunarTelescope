cmake_minimum_required(VERSION 4.0)

add_library(LunarTelescope STATIC)
target_include_directories(LunarTelescope PUBLIC ./ ../${LT_LUA_DIR} ../../${LT_LUA_DIR})

target_sources(LunarTelescope
	PRIVATE
		"LuaState.cpp"
		"LuaTable.cpp"
		"LuaStack.cpp"
		"LunarTelescope.h"
		"LuaState.h"
		"LuaObjects.h"
		"LuaStack.h"
		"LuaValue.h"
		"LuaFunction.cpp"
)

target_link_libraries(LunarTelescope PRIVATE Lua)
set_property(TARGET LunarTelescope PROPERTY CXX_STANDARD 23)
