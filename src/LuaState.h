#pragma once

#include "LuaStack.h"
#include "LuaObjects/LuaObjects.h"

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

		[[nodiscard]] LuaReturn<LuaValue> load_file(const std::filesystem::path& file) noexcept;
		[[nodiscard]] LuaReturn<LuaValue> do_string(const std::string& code) noexcept;

		template<auto func>
		void register_func(const std::string& name) noexcept;

		template<LuaType R, LuaType... ARGS>
		[[nodiscard]] LuaReturn<R> call_func(const std::string& name, const ARGS&... args) noexcept;
		template<LuaType... ARGS>
		LuaReturn<LuaNil> call_func_ignore_ret(const std::string& name, const ARGS&... args) noexcept;

		[[nodiscard]] LuaReturn<LuaValue> call_func_with_value(const std::string& name, std::initializer_list<LuaValue> args = {}) noexcept;

		template<LuaType T>
		[[nodiscard]] std::optional<T> get_global_variable(const std::string& name) noexcept;

		[[nodiscard]] LuaTable get_registry() noexcept;

		template<LuaType T>
		void set_global_variable(const std::string& name, const T& value);

		[[nodiscard]] LuaTable new_table();
		
		template<auto func>
		[[nodiscard]] LuaFunction create_function();

		template<auto func>
		[[nodiscard]] LuaFunction create_method();

		template<typename T>
		[[nodiscard]] LuaUserData create_userdata();

		template<typename T>
		void register_metatable(const LuaMetaTableData& table)
		{
			m_Stack->register_metatable<T>(table);
		}

		template<typename... ARGS>
		void register_classes()
		{
			([&]
			{
				register_metatable<ARGS>(ARGS::register_class(this));
			} (), ...);
		}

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

		template<typename T, auto func, typename R, typename... ARGS>
		friend int method_caller(lua_State* state);
	};

	// Used by create_caller
	template<typename T>
	void set_arg(LuaStack* stack, LuaState* state, T& t, int idx)
	{
		if constexpr (std::is_same<T, LuaState*>::value)
		{
			t = state;
		}
		else
		{
			// Must be user data
			if constexpr (std::is_pointer<T>::value)
			{
				if (!stack->check_type<LuaUserData>(idx))
				{
					throw std::runtime_error("Unexpected parameter type");
				}

				t = stack->get_userdata_from_stack<std::remove_pointer_t<T>>(idx);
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
	}

	template<auto func, typename RETURN, typename... ARGS>
	int create_caller(lua_State* state)
	{
		auto lunarState = LuaState(state);
		auto* stack = LuaStack::get_stack(state);
		std::tuple<ARGS...> args;
		int arg_count = 0;
		([&]
		{
			if (!std::is_same_v<ARGS, LuaState*>) { arg_count++; }
		} (), ...);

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
	void LuaState::register_func(const std::string& name) noexcept
	{
		m_Stack->register_func(name, get_caller<func>(func));
	}

	template<LuaType R, LuaType ...ARGS>
	LuaReturn<R> LuaState::call_func(const std::string& name, const ARGS&... args) noexcept
	{
		return std::move(m_Stack->call_func<R>(name, args...));
	}

	template<LuaType ...ARGS>
	LuaReturn<LuaNil> LuaState::call_func_ignore_ret(const std::string& name, const ARGS&... args) noexcept
	{
		return std::move(m_Stack->call_func_no_ret(name, args...));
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

	template<typename T, auto func, typename R, typename... ARGS>
	int method_caller(lua_State* state)
	{
		auto lunarState = LuaState(state);
		auto* stack = LuaStack::get_stack(state);
		std::tuple<T*, ARGS...> args;
		int arg_count = sizeof...(ARGS) + 1;

		std::apply([&](auto&&... t) { int i = 0 - arg_count; (
			(set_arg(stack, &lunarState, t, i++)), ...); }, args);

		if constexpr (std::is_same<R, void>::value)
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
	template<auto func, typename T, typename R, typename... ARGS>
	lua_CFunction get_method_caller(R(T::*func_arg)(ARGS...))
	{
		return &method_caller<T, func, R, ARGS...>;
	}

	template<auto func>
	inline LuaFunction LuaState::create_method()
	{
		m_Stack->push_function(get_method_caller<func>(func));
		auto method = LuaFunction(m_Stack);
		m_Stack->pop_from_stack(1);

		return std::move(method);
	}

	template<typename T>
	LuaUserData LuaState::create_userdata()
	{
		m_Stack->push_new_userdata(sizeof(T));
		auto data = LuaUserData(m_Stack);
		m_Stack->set_userdata_metatable<T>(-1);
		m_Stack->pop_from_stack(1);

		return std::move(data);
	}
}