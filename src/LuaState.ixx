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

export module LunarTelescope:LuaState;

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
		
		// Placeholder value for the struct
		uint32_t FooValue;
	};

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

		template<typename R = void, typename... ARGS>
		R call_func(const std::string& name, ARGS... args);

		template<typename T>
		std::optional<T> get_global_variable(const std::string& name);
		// Used for getting userData
		// TODO: userData
		template<typename T>
		T* get_global_variable(const std::string& name);

		template<typename T>
		void set_global_variable(const std::string& name, const T& value);

	private:
		LuaState(lua_State* lState);

		// func_args parameter is used to defer RETURN and ARGS from func
		template<auto func, typename RETURN, typename... ARGS>
		void register_func_impl(const std::string& name, RETURN(func_arg)(ARGS...));

		LuaStateData* get_state_data();

		lua_State* m_State = nullptr;

		// Indicates wether the object is a reference created to be passed 
		// to a C/C++ function called by lua
		bool m_IsRef = false;
	};

	// Used for retrieving parameters passed from lua code to a C/C++ function
	template<typename T>
	void set_arg(lua_State* l, LuaState* lunarState, T& t)
	{
		if constexpr (std::is_same<T, LuaState*>::value)
		{
			t = lunarState;
		}
		else if constexpr (std::is_same<T, bool>::value)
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
				else if constexpr (std::is_same<decltype(args), const char*>::value)
				{
					lua_pushstring(m_State, args);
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

	template<typename T>
	std::optional<T> LuaState::get_global_variable(const std::string& name)
	{
		lua_getglobal(m_State, name.c_str());
		if (lua_isnil(m_State, -1))
		{
			return std::nullopt;
		}

		if constexpr (std::is_same<T, bool>::value)
		{
			if (!lua_isboolean(m_State, -1))
			{
				return std::nullopt;
			}
			return lua_toboolean(m_State, -1);
		}
		else if constexpr (std::is_integral<T>::value)
		{
			if (!lua_isinteger(m_State, -1))
			{
				return std::nullopt;
			}
			return lua_tointeger(m_State, -1);
		}
		else if constexpr (std::is_floating_point<T>::value)
		{
			if (!lua_isnumber(m_State, -1))
			{
				return std::nullopt;
			}
			return lua_tonumber(m_State, -1);
		}
		else if constexpr (std::is_same<T, std::string>::value)
		{
			if (!lua_isstring(m_State, -1))
			{
				return std::nullopt;
			}
			return std::string(lua_tostring(m_State, -1));
		}
		else
		{
			static_assert(false, "Invalid type");
		}
	}

	template<typename T>
	T* LuaState::get_global_variable(const std::string& name)
	{
		static_assert(false, "UserData not implemented yet");

		// TODO: check if userData type has been registred

		// TODO: retrieve userData and type check metatable before returning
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
			static_assert(false, "UserData is not manipulated via set_global_vartiable");
		}
		else
		{
			static_assert(false, "Invalid global variable type");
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

				std::apply([&](auto&&... t) { ((set_arg(l, &lunarState, t)), ...); }, args);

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