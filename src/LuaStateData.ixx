module;

extern "C" {
#include <lua.h>
}

#include <unordered_map>
#include <cstdint>

export module LunarTelescope:LuaStateData;

namespace LT {

	// Struct to be stored in the lua registry
	// Allowing it to be retrived using the underlying lua_State 
	struct LuaStateData
	{
		LuaStateData() = default;
		~LuaStateData() = default;

		// Key for the lua userData in the registry holding this struct
		// TODO: add compile option to enable safety checks preventing this registry entry from being
		//       modified by outside code, disabled by default to avoid string comparison on every registry use
		static constexpr const char* DataKey = "LunarTelescopeStateData";

		// Number of instances that require the LuaState to be valid (e.g. LuaTable, ref to main LuaState, etc...)
		// Used when destroying LuaState to throw if there's any left
		int32_t DependantObjectsCount = 0;

		// Used by LuaTable objects representing a stack table
		std::unordered_map<std::intptr_t, int> StackTablePositions;

		static LuaStateData* get_state_data(lua_State* state);
	};

}