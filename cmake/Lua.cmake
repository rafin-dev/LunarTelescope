if((LT_USE_LUA_PACKAGE))
	find_package(Lua REQUIRED)
	return()
endif()

if(NOT DEFINED LT_LUA_DIR)
	set(LT_LUA_DIR src/vendor/lua-5.5.1/src)
endif()

project(Lua)

include_directories(Lua LT_LUA_DIR)

file(GLOB LUA_SRC ${LT_LUA_DIR}/*.c ${LT_LUA_DIR}/*.h)

add_library(Lua ${LUA_SRC})
