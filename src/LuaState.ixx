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

	export class LuaState
	{
	public:
		LuaState();
		~LuaState();

		void load_file(const std::filesystem::path& file);

		template<auto func>
		void register_func(const std::string& name);

	private:
		// func_args paramter is used to defer RETURN and ARGS from func
		template<auto func, typename RETURN, typename... ARGS>
		void register_func_impl(const std::string& name, RETURN(func_arg)(ARGS...));

	private:
		lua_State* m_State = nullptr;
	};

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

	template<auto func>
	void LuaState::register_func(const std::string& name)
	{
		register_func_impl<func>(name, &func);
	}

	template<auto func, typename RETURN, typename ...ARGS>
	void LuaState::register_func_impl(const std::string& name, RETURN(func_arg)(ARGS...))
	{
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

}