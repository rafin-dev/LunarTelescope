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

import :LuaTable;
import :LuaStack;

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
		std::optional<R> call_func(const std::string& name, const ARGS&... args);
		template<typename... ARGS>
		void call_func_no_ret(const std::string& name, const ARGS&... args);

		template<typename T>
		std::optional<T> get_global_variable(const std::string& name);

		template<typename T>
		void set_global_variable(const std::string& name, const T& value);

		LuaTable new_table();

		// Optional method to be called before destroying LuaState object
		// will throw if state should not be destroyed
		void close_state();

	private:
		LuaState(lua_State* lState);

		lua_State* m_State = nullptr;
		LuaStack* m_Stack = nullptr;

		// Indicates wether the object is a reference created to be passed 
		// to a C/C++ function called by lua
		bool m_IsRef = false;

		template<auto func, typename RETURN, typename... ARGS>
		friend int create_caller(lua_State*);

		template<typename T>
		friend void set_arg(LuaStack* stack, LuaState* state, T& t, int idx, int count);
	};

	// Used by register_func's caller
	template<typename T>
	void set_arg(LuaStack* stack, LuaState* state, T& t, int idx)
	{
		bool correctType = false;
		if constexpr (std::is_same<T, bool>::value)
		{
			correctType = stack->check_type<LuaTypeBoolean>(idx);
		}
		
		if (!correctType)
		{
			//throw std::runtime_error("Unexpected parameter type");
		}

		t = *stack->get_from_stack<T>(idx);
	}
	template<>
	void set_arg(LuaStack* stack, LuaState* state, LuaState*& t, int idx)
	{
		if (idx != -1)
		{
			throw std::logic_error("LuaState* can only be the last parameter");
		}

		t = state;
	}

	template<auto func, typename RETURN, typename... ARGS>
	int create_caller(lua_State* state)
	{
		auto lunarState = LuaState(state);
		auto* stack = LuaStack::get_stack(state);
		std::tuple<ARGS...> args;
		int arg_count = sizeof...(ARGS);

		std::apply([&](auto&&... t) { int i = 0 - arg_count; (
			(set_arg(stack, &lunarState, t, i++)), ...); }, args);

		if constexpr (std::is_same<RETURN, void>::value)
		{
			std::apply(func, args);
			return 0;
		}
		else
		{
			stack->push_to_stack(std::apply(func, args));
			return 1;
		}
	}
	template<auto func, typename RETURN, typename... ARGS>
	static lua_CFunction get_caller(RETURN(func_arg)(ARGS...))
	{
		return &create_caller<func, RETURN, ARGS...>;
	}

	template<auto func>
	void LuaState::register_func(const std::string& name)
	{
		m_Stack->register_func(name, get_caller<func>(&func));
	}

	template<typename R, typename ...ARGS>
	std::optional<R> LuaState::call_func(const std::string& name, const ARGS&... args)
	{
		return std::move(m_Stack->call_func<R>(name, args...));
	}

	template<typename ...ARGS>
	void LuaState::call_func_no_ret(const std::string& name, const ARGS&... args)
	{
		m_Stack->call_func_no_ret(name, args...);
	}

	template<typename T>
	std::optional<T> LuaState::get_global_variable(const std::string& name)
	{
		m_Stack->push_from_global(name);
		auto result = m_Stack->get_from_stack<T>(-1);
		m_Stack->pop_from_stack(1);
		return std::move(result);
	}

	template<typename T>
	void LuaState::set_global_variable(const std::string& name, const T& value)
	{
		m_Stack->set_global(name, value);
	}
}