extern "C" {
#include <lua.h>
}
#include <filesystem>
export module LunarTelescope:LuaState;

namespace LT {

	export class LuaState
	{
	public:
		LuaState();
		~LuaState();

		void load_file(const std::filesystem::path& file);

	private:
		lua_State* m_State = nullptr;
	};

}