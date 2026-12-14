module;

extern "C" {
#include <lua.h>
}

#include <string>
#include <filesystem>
#include <iostream>
#include <tuple>
#include <functional>
#include <type_traits>

export module LunarTelescope:LuaState;

namespace LT {

	// Used for retrieving parameters passed from lua code to a C/C++ function
	template<typename T>
	void set_arg(lua_State* l, T& t)
	{
		if constexpr (std::is_same<T, bool>::value)
		{
			t = lua_toboolean(l, 1);
		}
		else if constexpr (std::is_integral<T>::value)
		{
			t = lua_tointeger(l, 1);
		}
		else if constexpr (std::is_floating_point<T>::value)
		{
			t = lua_tonumber(l, 1);
		}
		else if constexpr (std::is_same<T, std::string>::value)
		{
			t = std::string(lua_tostring(l, 1));
		}
	}

	// Source - https://stackoverflow.com/a/74985611
	// Posted by S. Gleissner, modified by community. See post 'Timeline' for change history
	// Retrieved 2026-12-14, License - CC BY-SA 4.0
	template<typename R, typename... ARGS>
	static R return_type(R(*)(ARGS...));  // forward declaration only for decltype

	export class LuaState
	{
	public:
		LuaState();
		~LuaState();

		void load_file(const std::filesystem::path& file);

		template<auto func, typename RETURN = void, typename... ARGS>
		void register_func(const std::string& name)
		{
			static_assert(std::is_same_v<RETURN, decltype(return_type(func))>, "Wrong return type");

			auto caller = [](lua_State* l)
				{
					std::tuple<ARGS...> args;

					std::apply([&](auto&&... t) 
						{
							((
								set_arg(l, t)
							), ...);
						},
					args);

					if constexpr (std::is_same<RETURN, void>::value)
					{
						std::apply(func, args);
						return 0;
					}
					else
					{
						if constexpr (std::is_same<RETURN, bool>::value)
						{
							lua_pushboolean(l, std::apply(func, args));
						}
						else if constexpr (std::is_integral<RETURN>::value)
						{
							lua_pushinteger(l, std::apply(func, args));
						}
						else if constexpr (std::is_floating_point<RETURN>::value)
						{
							lua_pushnumber(l, std::apply(func, args));
						}
						else if constexpr (std::is_same<RETURN, std::string>::value)
						{
							lua_pushstring(l, std::apply(func, args).c_str());
						}
						return 1;	
					}
				};

			lua_pushcfunction(m_State, caller);
			lua_setglobal(m_State, name.c_str());
		}

	private:
		lua_State* m_State = nullptr;
	};

}