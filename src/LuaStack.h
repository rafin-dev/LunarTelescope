#pragma once

extern "C" {
#include <lua.h>
#include <lauxlib.h>
}

#include <unordered_map>
#include <cstdint>
#include <string>
#include <format>
#include <filesystem>
#include <stdexcept>
#include <optional>
#include <variant>
#include <vector>

namespace LT {

	struct LuaNil {};
	struct LuaFunction {};
	class LuaTable;
	class LuaValue;

	using LuaValueList = std::vector<LuaValue>;


	template<typename T>
	concept LuaType =
		std::is_same<T, LuaNil>::value ||
		std::is_same<T, bool>::value ||
		std::is_integral<T>::value ||
		std::is_floating_point<T>::value ||
		std::is_same<T, std::string>::value ||
		std::is_same<T, LuaTable>::value ||
		std::is_same<T, LuaFunction>::value ||
		std::is_same<T, LuaValueList>::value;

	class LuaStack
	{
	public:
		~LuaStack() = default;

		[[nodiscard]] static LuaStack* create_stack_manager_for_state(lua_State* state);
		[[nodiscard]] static LuaStack* get_stack(lua_State* state);

		[[nodiscard]] bool can_safely_close() const noexcept { return m_DependantObjectsCount == 0 && get_count_over_clean() == 0; }
		[[nodiscard]] int32_t get_dependant_count() const noexcept { return m_DependantObjectsCount; }
		[[nodiscard]] inline int get_count_over_clean() const noexcept { return lua_gettop(m_State) - m_DependObjStackPos.size(); }

		void new_state_ref() noexcept { m_DependantObjectsCount += 1; }
		void delete_state_ref() noexcept { m_DependantObjectsCount -= 1; }

		void load_file(const std::filesystem::path& file);
		void do_string(const std::string& code);

		template<typename R, typename... ARGS>
		[[nodiscard]] std::optional<R> call_func(const std::string& name, const ARGS&... args);
		template<typename... ARGS>
		void call_func_no_ret(const std::string& name, const ARGS&... args);

		void push_from_global(const std::string& name);
		
		template<typename T>
		void set_global(const std::string& name, const T& value);

		void push_new_table();

		// Associates the top of the stack with the given key
		void insert_stack_object(std::intptr_t key);
		// Removes given key and adjust necessary indexes
		void remove_stack_object(std::intptr_t key);
		// Changes ownership of stack index
		void move_stack_object(std::intptr_t oldKey, std::intptr_t newKey);

		void push_stack_obj(std::intptr_t obj);

		template<typename T>
		void push_to_stack(const T& value);

		void pop_from_stack(int32_t count);

		// Should only be used after catching an exception
		void clean_stack();

		template<typename T>
		[[nodiscard]] std::optional<T> get_from_stack(int32_t idx);

		template<typename K, typename V>
		[[nodiscard]] std::optional<V> get_table_field(const K& key);

		template<typename K, typename V>
		void set_table_field(const K& key, const V& value);

		void register_func(const std::string& name, lua_CFunction func);

		template<LuaType type>
		[[nodiscard]] bool check_type(int32_t idx) const noexcept;

	private:
		static constexpr const char* STACK_REGISTRY_KEY   = "LUA_STACK_REGISTRY_ENTRY";
		static constexpr const char* STACK_METATABLE_NAME = "LUA_STACK_METATABLE";

		LuaStack(lua_State* state);

		inline void check_idx(int32_t idx) const
		{
			// Trying to directly use the stack object values
			if (idx > get_count_over_clean())
			{
				throw std::invalid_argument(std::format("{} is out of usable stack bounds", idx));
			}
		}

		lua_State* m_State = nullptr;

		// Number of valid StateRefs, Tables, etc...
		int32_t m_DependantObjectsCount = 0;

		// Used by living LuaTables, LuaFunctions, etc... to keep track of their lua objects on the stack
		std::unordered_map<std::intptr_t, int> m_DependObjStackPos;
	};

	template<typename... ARGS>
	void set_up_func_call(const std::string& name, LuaStack* stack, const ARGS&... args)
	{
		stack->push_from_global(name);
		if (!stack->check_type<LuaFunction>(-1))
		{
			stack->pop_from_stack(1);
			throw std::logic_error(std::format("{} is not a function", name));
		}

		([&]
		{
			stack->push_to_stack(args);
		} (), ...);
	}

	template<typename R, typename ...ARGS>
	std::optional<R> LuaStack::call_func(const std::string& name, const ARGS & ...args)
	{
		set_up_func_call(name, this, args...);

		if (lua_pcall(m_State, sizeof...(ARGS), 1, 0) != LUA_OK)
		{
			throw std::runtime_error(*get_from_stack<std::string>(-1));
		}

		auto result = get_from_stack<R>(-1);
		pop_from_stack(1);

		return result;
	}

	template<typename ...ARGS>
	void LuaStack::call_func_no_ret(const std::string& name, const ARGS & ...args)
	{
		set_up_func_call(name, this, args...);

		if (lua_pcall(m_State, sizeof...(ARGS), 0, 0) != LUA_OK)
		{
			throw std::runtime_error(*get_from_stack<std::string>(-1));
		}
	}

	template<typename T>
	void LuaStack::set_global(const std::string& name, const T& value)
	{
		push_to_stack(value);

		lua_setglobal(m_State, name.c_str());
	}

	template<typename T>
	void LuaStack::push_to_stack(const T& value)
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
		else if constexpr (std::is_same<T, const char*>::value)
		{
			lua_pushstring(m_State, value);
		}
		else if constexpr (std::is_same<T, LuaTable>::value)
		{
			if (value.m_Stack == this)
			{
				push_stack_obj(value.get_id());
			}
			else if (true) // TODO: check that it's from a related thread
			{
				throw std::logic_error("Getting tables from diferent threads has not been implemented");
				// TODO: get table ref through the global table
				// value.m_Stack->set_global(THREAD_CHANNEL, value);
				// push_from_global(THREAD_CHANNEL);
			}
			else
			{
				throw std::logic_error("You cannot push a table from an unrelated LuaState");
			}
		}
		else
		{
			static_assert(false, "Invalid type to push_to_stack");
		}
	}

	template<typename T>
	std::optional<T> LuaStack::get_from_stack(int32_t idx)
	{
		check_idx(idx);

		std::optional<T> result = std::nullopt;
		if constexpr (std::is_same<T, bool>::value)
		{
			result = lua_toboolean(m_State, idx);
		}
		else if constexpr (std::is_integral<T>::value)
		{
			if (lua_isinteger(m_State, idx))
			{
				result = static_cast<T>(lua_tointeger(m_State, idx));
			}
		}
		else if constexpr (std::is_floating_point<T>::value)
		{
			if (lua_isnumber(m_State, idx))
			{
				result = static_cast<T>(lua_tonumber(m_State, idx));
			}
		}
		else if constexpr (std::is_same<T, std::string>::value)
		{
			if (lua_isstring(m_State, idx))
			{
				result = std::string(lua_tostring(m_State, idx));
			}
		}
		else if constexpr (std::is_same<T, LuaTable>::value)
		{
			if (lua_istable(m_State, idx))
			{
				lua_pushvalue(m_State, idx);
				result.emplace(LuaTable(this));
				pop_from_stack(1);
			}
		}
		else
		{
			static_assert(false, "Invalid type to get_from_stack");
		}

		return std::move(result);
	}

	template<typename K, typename V>
	std::optional<V> LuaStack::get_table_field(const K& key)
	{
		if (!lua_istable(m_State, -1))
		{
			throw std::logic_error("Not a table");
		}
		push_to_stack(key);

		lua_gettable(m_State, -2);
		auto result = get_from_stack<V>(-1);
		// Pop value and leave table
		pop_from_stack(1);

		return std::move(result);
	}

	template<typename K, typename V>
	void LuaStack::set_table_field(const K& key, const V& value)
	{
		if (!lua_istable(m_State, -1))
		{
			throw std::logic_error("Not a table");
		}
		push_to_stack(key);
		push_to_stack(value);

		lua_settable(m_State, -3);
	}

	template<LuaType type>
	bool LuaStack::check_type(int32_t idx) const noexcept
	{
		check_idx(idx);

		if constexpr (std::is_same<type, LuaNil>::value)
		{
			return lua_isnil(m_State, idx);
		}
		if constexpr (std::is_same<type, bool>::value)
		{
			return lua_isboolean(m_State, idx);
		}
		else if constexpr (std::is_integral<type>::value)
		{
			return lua_isinteger(m_State, idx);
		}
		else if constexpr (std::is_floating_point<type>::value)
		{
			return lua_isnumber(m_State, idx);
		}
		else if constexpr (std::is_same<type, std::string>::value)
		{
			return lua_isstring(m_State, idx);
		}
		else if constexpr (std::is_same<type, LuaTable>::value)
		{
			return lua_istable(m_State, idx);
		}
		else if constexpr (std::is_same<type, LuaFunction>::value)
		{
			return lua_isfunction(m_State, idx);
		}
		else
		{
			static_assert(false, "Invalid LuaType value");
		}
	}
}
