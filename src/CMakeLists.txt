cmake_minimum_required(VERSION 4.0)

add_library(LunarTelescope STATIC)
target_include_directories(LunarTelescope PUBLIC ./ ../${LT_LUA_DIR} ../../${LT_LUA_DIR})

target_sources(LunarTelescope
	PRIVATE
		"LuaState.cpp"
		"LuaStack.cpp"
		"LunarTelescope.h"
		"LuaState.h"
		"LuaStack.h"
		"LuaValue.h"

		"LuaObjects/LuaObjects.h"
		"LuaObjects/LuaTable.cpp"
		"LuaObjects/LuaFunction.cpp"
		"LuaObjects/LuaUserData.cpp"
)

target_link_libraries(LunarTelescope PRIVATE Lua)
set_property(TARGET LunarTelescope PROPERTY CXX_STANDARD 23)
