#pragma once

#include "LuaStack.h"

extern "C" {
#include <lua.h>
}

#include <string>
#include <filesystem>
#include <tuple>
#include <functional>
#include <type_traits>
#include <optional>

namespace LT {

	class LuaState
	{
	public:
		LuaState();
		~LuaState() noexcept;

		LuaState(const LuaState& state) = delete;
		LuaState& operator=(const LuaState& state) = delete;

		[[nodiscard]] LuaValue load_file(const std::filesystem::path& file);
		[[nodiscard]] LuaValue do_string(const std::string& code);

		template<auto func>
		void register_func(const std::string& name);

		template<LuaType R, LuaType... ARGS>
		[[nodiscard]] std::optional<R> call_func(const std::string& name, const ARGS&... args);
		template<LuaType... ARGS>
		void call_func_no_ret(const std::string& name, const ARGS&... args);

		[[nodiscard]] LuaValue call_func_with_value(const std::string& name, std::initializer_list<LuaValue> args = {});

		template<LuaType T>
		[[nodiscard]] std::optional<T> get_global_variable(const std::string& name) noexcept;

		template<LuaType T>
		void set_global_variable(const std::string& name, const T& value);

		[[nodiscard]] LuaTable new_table();
		
		template<auto func>
		[[nodiscard]] LuaFunction create_function();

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
	};

	// Used by register_func's caller
	template<typename T>
	void set_arg(LuaStack* stack, LuaState* state, T& t, int idx)
	{
		if constexpr (std::is_same<T, LuaState*>::value)
		{
			if (idx != -1)
			{
				throw std::logic_error("LuaState* can only be the last parameter");
			}

			t = state;
		}
		else
		{
			if (!stack->check_type<T>(idx))
			{
				throw std::runtime_error("Unexpected parameter type");
			}

			t = *stack->get_from_stack<T>(idx);
		}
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
	lua_CFunction get_caller(RETURN(*func_arg)(ARGS...))
	{
		return &create_caller<func, RETURN, ARGS...>;
	}

	template<auto func>
	void LuaState::register_func(const std::string& name)
	{
		m_Stack->register_func(name, get_caller<func>(func));
	}

	template<LuaType R, LuaType ...ARGS>
	std::optional<R> LuaState::call_func(const std::string& name, const ARGS&... args)
	{
		return std::move(m_Stack->call_func<R>(name, args...));
	}

	template<LuaType ...ARGS>
	void LuaState::call_func_no_ret(const std::string& name, const ARGS&... args)
	{
		m_Stack->call_func_no_ret(name, args...);
	}

	template<LuaType T>
	std::optional<T> LuaState::get_global_variable(const std::string& name) noexcept
	{
		m_Stack->push_from_global(name);
		std::optional<T> result = std::nullopt;

		if (m_Stack->check_type<T>(-1))
		{
			result = m_Stack->get_from_stack<T>(-1);
		}
		
		m_Stack->pop_from_stack(1);
		return std::move(result);
	}

	template<LuaType T>
	void LuaState::set_global_variable(const std::string& name, const T& value)
	{
		m_Stack->set_global(name, value);
	}

	template<auto func>
	LuaFunction LuaState::create_function()
	{
		m_Stack->push_function(get_caller<func>(func));
		auto luaFunc = LuaFunction(m_Stack);
		m_Stack->pop_from_stack(1);

		return std::move(luaFunc);
	}
}