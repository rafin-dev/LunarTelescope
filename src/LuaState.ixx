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

		template<typename R = void, typename... ARGS>
		R call_func(const std::string& name, ARGS... args);

	private:
		// func_args paramter is used to defer RETURN and ARGS from func
		template<auto func, typename RETURN, typename... ARGS>
		void register_func_impl(const std::string& name, RETURN(func_arg)(ARGS...));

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
		else
		{
			static_assert(false, "Invalid argument type");
		}
	}

	// Used for setting parameters when calling lua functions
	template<typename T>
	void push_param(lua_State* l, T param)
	{
		if constexpr (std::is_same<T, bool>::value)
		{
			lua_pushboolean(l, param);
		}
		else if constexpr (std::is_integral<T>::value)
		{
			lua_pushinteger(l, param);
		}
		else if constexpr (std::is_floating_point<T>::value)
		{
			lua_pushnumber(l, param);
		}
		else if constexpr (std::is_same<T, std::string>::value)
		{
			lua_pushstring(l, param.c_str());
		}
		else
		{
			static_assert(false, "Invalid parameter type");
		}
	}

	template<auto func>
	void LuaState::register_func(const std::string& name)
	{
		// Pass func as a paramter to allow RETURN and ARGS to be defered from it
		register_func_impl<func>(name, &func);
	}

	template<typename R, typename ...ARGS>
	R LuaState::call_func(const std::string& name, ARGS... args)
	{
		lua_getglobal(m_State, name.c_str());

		([&]
		{
				if constexpr (std::is_same<decltype(args), bool>::value)
				{
					lua_pushboolean(m_State, args);
				}
				else if constexpr (std::is_integral<decltype(args)>::value)
				{
					lua_pushinteger(m_State, args);
				}
				else if constexpr (std::is_floating_point<decltype(args)>::value)
				{
					lua_pushnumber(m_State, args);
				}
				else if constexpr (std::is_same<decltype(args), std::string>::value)
				{
					lua_pushstring(m_State, args.c_str());
				}
				else
				{
					static_assert(false, "Invalid argument");
				}
		} (),
		...);

		// (lua_State*, argument count, wether it has a return value, ...)
		if (lua_pcall(m_State, sizeof...(ARGS), !(std::is_same<R, void>::value), 0) != 0)
		{
			throw new std::runtime_error (std::format("Error at lua function {}: {}", 
				name, lua_tostring(m_State, -1)));
		}

		if constexpr (std::is_same<R, void>::value)
		{
			return;
		}
		else
		{
			R return_value;
			if constexpr (std::is_integral<R>::value)
			{
				if (!lua_isinteger(m_State, -1))
				{
					throw std::runtime_error(std::format("Lua function {} expected to return an integer!", name));
				}
				return_value = lua_tointeger(m_State, -1);
			}
			else if constexpr (std::is_floating_point<R>::value)
			{
				if (!lua_isnumber(m_State, -1))
				{
					throw std::runtime_error(std::format("Lua function {} expected to return a number!", name));
				}
				return_value = lua_tonumber(m_State, -1);
			}
			else if constexpr (std::is_same<R, std::string>::value)
			{
				if (!lua_isstring(m_State, -1))
				{
					throw std::runtime_error(std::format("Lua function {} expected to return a string!", name));
				}
				return_value = lua_tostring(m_State, -1);
			}
			else
			{
				static_assert(false, "Invalid lua return type");
			}
			lua_pop(m_State, 1);
			return return_value;
		}
	}

	template<auto func, typename RETURN, typename ...ARGS>
	void LuaState::register_func_impl(const std::string& name, RETURN(func_arg)(ARGS...))
	{
		auto caller = [](lua_State* l)
			{
				std::tuple<ARGS...> args;

				std::apply([&](auto&&... t) { ((set_arg(l, t)), ...); }, args);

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