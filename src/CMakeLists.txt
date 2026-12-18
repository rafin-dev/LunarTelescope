cmake_minimum_required(VERSION 4.0)

include_directories(LunarTelescope ./ ../${LT_LUA_DIR})

add_library(LunarTelescope OBJECT)

target_sources(LunarTelescope
	PUBLIC
	FILE_SET modules
	TYPE CXX_MODULES
	FILES
		"LunarTelescope.ixx"
		"LuaState.ixx"
		"LuaTable.ixx"
		"LuaStateData.ixx"
		"LuaStack.ixx"
	PRIVATE
		"LuaState.cpp"
		"LuaTable.cpp"
		"LuaStack.cpp"
)

target_link_libraries(LunarTelescope PRIVATE Lua)
set_property(TARGET LunarTelescope PROPERTY CXX_STANDARD 23)
