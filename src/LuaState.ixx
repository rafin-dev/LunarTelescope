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
#include <optional>
#include <typeindex>

export module LunarTelescope:LuaState;

import :LuaStateData;
import :LuaTable;

namespace LT {

	export class LuaState
	{
	public:
		LuaState();
		~LuaState();

		LuaState(const LuaState& state) = delete;
		LuaState& operator=(const LuaState& state) = delete;

		void load_file(const std::filesystem::path& file);

		template<auto func>
		void register_func(const std::string& name);

		template<typename R, typename... ARGS>
		std::optional<R> call_func(const std::string& name, ARGS... args);

		template<typename R = void, typename... ARGS>
		void call_func_no_ret(const std::string& name, const ARGS&... args);

		template<typename T>
		std::optional<T> get_global_variable(const std::string& name);

		template<typename T>
		void set_global_variable(const std::string& name, const T& value);
		template<>
		void set_global_variable<LuaTable>(const std::string& name, const LuaTable& table);

		LuaTable new_table();

		// Optional method to be called before destroying LuaState object
		// will throw if state should not be destroyed
		void close_state();

	private:
		LuaState(lua_State* lState);

		// func_args parameter is used to defer RETURN and ARGS from func
		template<auto func, typename RETURN, typename... ARGS>
		void register_func_impl(const std::string& name, RETURN(func_arg)(ARGS...));

		lua_State* m_State = nullptr;
		LuaStateData* m_StateData = nullptr;

		// Indicates wether the object is a reference created to be passed 
		// to a C/C++ function called by lua
		bool m_IsRef = false;
	};

	// Used for retrieving parameters passed from lua code to a C/C++ function
	template<int count, typename T>
	void set_arg(lua_State* l, LuaState* lunarState, T& t, int index)
	{
		if constexpr (std::is_same<T, LuaState*>::value)
		{
			if (std::abs(index) != count)
			{
				throw std::logic_error("LuaState* can only be the last parameter of a function");
			}
			t = lunarState;
			return;
		}
		else if constexpr (std::is_same<T, bool>::value)
		{
			t = lua_toboolean(l, index);
		}
		else if constexpr (std::is_integral<T>::value)
		{
			t = lua_tointeger(l, index);
		}
		else if constexpr (std::is_floating_point<T>::value)
		{
			t = lua_tonumber(l, index);
		}
		else if constexpr (std::is_same<T, std::string>::value)
		{
			t = std::string(lua_tostring(l, index));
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

	template<typename... ARGS>
	void push_args(lua_State* state, ARGS... args)
	{
		int idx = 1;
		([&]
		{
			idx += 1;

			using arg_type = decltype(args);
			if constexpr (std::is_same<arg_type, bool>::value)
			{
				lua_pushboolean(state, args);
			}
			else if constexpr (std::is_integral<arg_type>::value)
			{
				lua_pushinteger(state, args);
			}
			else if constexpr (std::is_floating_point<arg_type>::value)
			{
				lua_pushnumber(state, args);
			}
			else if constexpr (std::is_same<arg_type, std::string>::value)
			{
				lua_pushstring(state, args.c_str());
			}
			else if constexpr (std::is_same<arg_type, const char*>::value)
			{
				lua_pushstring(state, args);
			}
			else if constexpr (std::is_same<arg_type, LuaTable>::value)
			{
				if (args.is_global())
				{
					std::cout << "Passing global" << std::endl;
					lua_getglobal(state, args.m_Identifier->c_str());
				}
				else
				{
					std::cout << "Passing local" << std::endl;
					auto i = args.get_stack_table_index() - idx;
					lua_pushvalue(state, i);
				}
			}
			else
			{
				static_assert(false, "Invalid argument");
			}
		} (),
		...);
	}

	template<auto func>
	void LuaState::register_func(const std::string& name)
	{
		// Pass func as a paramter to allow RETURN and ARGS to be defered from it
		register_func_impl<func>(name, &func);
	}

	template<typename R, typename ...ARGS>
	std::optional<R> LuaState::call_func(const std::string& name, ARGS... args)
	{
		static_assert(!std::is_void<R>::value, "call_func requires a return type, use call_func_no_return instead");

		lua_getglobal(m_State, name.c_str());
		if (!lua_isfunction(m_State, -1))
		{
			throw std::runtime_error(std::format("Global {} is not a function", name));
		}

		push_args(m_State, args...);

		// (lua_State*, argument count, wether it has a return value, ...)
		if (lua_pcall(m_State, sizeof...(ARGS), 1, 0) != 0)
		{
			throw new std::runtime_error (std::format("Error at lua function {}: {}", 
				name, lua_tostring(m_State, -1)));
		}

		std::optional<R> return_value = std::nullopt;
		if constexpr (std::is_integral<R>::value)
		{
			if (lua_isinteger(m_State, -1))
			{
				return_value = lua_tointeger(m_State, -1);
			}
		}
		else if constexpr (std::is_floating_point<R>::value)
		{
			if (lua_isnumber(m_State, -1))
			{
				return_value = lua_tonumber(m_State, -1);
			}
		}
		else if constexpr (std::is_same<R, std::string>::value)
		{
			if (lua_isstring(m_State, -1))
			{
				return_value = lua_tostring(m_State, -1);
			}
		}
		else if constexpr (std::is_same<R, LuaTable>::value)
		{
			if (lua_istable(m_State, -1))
			{
				return_value.emplace(LuaTable(m_State));

				// Copy the ref to account for poping
				lua_pushvalue(m_State, -1);
			}
		}
		else
		{
			static_assert(false, "Invalid lua return type");
		}
		lua_pop(m_State, 1);
		return return_value;
	}


	template<typename R, typename ...ARGS>
	void LuaState::call_func_no_ret(const std::string& name, const ARGS&... args)
	{
		lua_getglobal(m_State, name.c_str());
		if (!lua_isfunction(m_State, -1))
		{
			throw std::runtime_error(std::format("Global {} is not a function", name));
		}

		push_args(m_State, args...);

		if (lua_pcall(m_State, sizeof...(ARGS), 0, 0) != LUA_OK)
		{
			auto err = lua_tostring(m_State, -1);
			throw new std::runtime_error(std::format("Error at lua function {}: {}",
				name, err));
		}
	}

	template<typename T>
	std::optional<T> LuaState::get_global_variable(const std::string& name)
	{
		lua_getglobal(m_State, name.c_str());
		if (lua_isnil(m_State, -1))
		{
			lua_pop(m_State, 1);
			return std::nullopt;
		}

		std::optional<T> value = std::nullopt;
		if constexpr (std::is_same<T, bool>::value)
		{
			if (lua_isboolean(m_State, -1))
			{
				value = lua_toboolean(m_State, -1);
			}
		}
		else if constexpr (std::is_integral<T>::value)
		{
			if (lua_isinteger(m_State, -1))
			{
				value = lua_tointeger(m_State, -1);
			}
		}
		else if constexpr (std::is_floating_point<T>::value)
		{
			if (lua_isnumber(m_State, -1))
			{
				value = lua_tonumber(m_State, -1);
			}
		}
		else if constexpr (std::is_same<T, std::string>::value)
		{
			if (lua_isstring(m_State, -1))
			{
				value = std::string(lua_tostring(m_State, -1));
			}
		}
		else if constexpr (std::is_same<T, LuaTable>::value)
		{
			if (lua_istable(m_State, -1))
			{
				value = LuaTable(m_State, name);
			}
		}
		else
		{
			static_assert(false, "Invalid type");
		}

		lua_pop(m_State, 1);
		return std::move(value);
	}

	template<typename T>
	void LuaState::set_global_variable(const std::string& name, const T& value)
	{
		if constexpr (std::is_same<T, bool>::value)
		{
			lua_pushboolean(m_State, value);
		}
		else if constexpr (std::is_integral<T>::value)
		{
			lua_pushinteger(m_State, value);
		}
		else if constexpr (std::is_floating_point<T>::value)
		{
			lua_pushnumber(m_State, value);
		}
		else if constexpr (std::is_same<T, std::string>::value)
		{
			lua_pushstring(m_State, value.c_str());
		}
		else if constexpr (std::is_pointer<T>::value)
		{
			static_assert(false, "UserData is not manipulated via set_global_variable");
		}
		else
		{
			static_assert(false, "Invalid global variable type");
		}

		lua_setglobal(m_State, name.c_str());
	}

	template<>
	void LuaState::set_global_variable<LuaTable>(const std::string& name, const LuaTable& table)
	{
		// Make table top of stack
		if (table.is_global())
		{
			lua_getglobal(m_State, table.m_Identifier->c_str());
		}
		else
		{
			lua_pushvalue(m_State, table.get_stack_table_index());
		}

		if (!lua_istable(m_State, -1))
		{
			throw std::runtime_error("Table is no longer table");
		}

		lua_setglobal(m_State, name.c_str());
	}

	template<auto func, typename RETURN, typename ...ARGS>
	void LuaState::register_func_impl(const std::string& name, RETURN(func_arg)(ARGS...))
	{
		auto caller = [](lua_State* l)
			{
				auto lunarState = LuaState(l);
				std::tuple<ARGS...> args;

				std::apply([&](auto&&... t) { int i = 0; ((set_arg<sizeof...(ARGS)>(l, &lunarState, t, i -= 1)), ...); }, args);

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