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
#include <expected>

namespace LT {

	template<typename T>
	using LuaReturn = std::expected<T, std::string>;

	// Forward declarations are necessary due to circular nature of the architecure
	// LuaValue may hold a LuaTable/LuaFunction etc...
	// But LuaTable/LuaFunction have methods that take and/or return a LuaValue
	class LuaTable;
	class LuaFunction;
	class LuaUserData;

	struct LuaNil {};
	class LuaValue;
	struct LuaMetaTableData;

	// Only used by the library to represent multiple values returned by a function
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
		std::is_same<T, LuaUserData>::value ||
		std::is_same<T, LuaValueList>::value;

	template<typename T>
	concept LuaTypeOrValue = LuaType<T> || std::is_same<T, LuaValue>::value;

	class LuaStack
	{
	public:
		~LuaStack() = default;

		[[nodiscard]] static LuaStack* create_stack_manager_for_state(lua_State* state);
		[[nodiscard]] static LuaStack* get_stack(lua_State* state);

		[[nodiscard]] bool can_safely_close() const noexcept { return m_DependantObjectsCount == 0 && get_count_over_clean() == 0; }
		[[nodiscard]] int32_t get_dependant_count() const noexcept { return m_DependantObjectsCount; }
		// Returns the number of stack items that are not LuaObject "anchors"
		[[nodiscard]] inline int get_count_over_clean() const noexcept { return lua_gettop(m_State) - m_DependObjStackPos.size(); }

		void new_state_ref() noexcept { m_DependantObjectsCount += 1; }
		void delete_state_ref() noexcept { m_DependantObjectsCount -= 1; }

		[[nodiscard]] LuaReturn<LuaValue> load_file(const std::filesystem::path& file);
		[[nodiscard]] LuaReturn<LuaValue> do_string(const std::string & code);

		template<typename R, LuaTypeOrValue... ARGS>
		[[nodiscard]] LuaReturn<R> call_func(const std::string& name, const ARGS&... args);
		template<LuaTypeOrValue... ARGS>
		LuaReturn<LuaNil> call_func_no_ret(const std::string& name, const ARGS&... args);

		// Used for functions that return more than 1 type of value or more than 1 value
		[[nodiscard]] LuaReturn<LuaValue> call_func_with_value(const std::string& name, std::initializer_list<LuaValue> args);

		template<LuaType R, LuaTypeOrValue... ARGS>
		[[nodiscard]] LuaReturn<R> call_top_of_stack(const ARGS&... args);

		template<LuaTypeOrValue... ARGS>
		LuaReturn<LuaNil> call_top_of_stack_no_ret(const ARGS&... args);

		[[nodiscard]] LuaReturn<LuaValue> call_top_of_stack_with_value(std::initializer_list<LuaValue> args);

		void push_from_global(const std::string& name);
		void push_registry_table();
		
		template<LuaType T>
		void set_global(const std::string& name, const T& value);

		void push_new_table();
		void push_function(lua_CFunction func);
		void push_new_userdata(size_t size);

		template<typename T>
		void set_userdata_metatable(int32_t idx);

		// Associates the top of the stack with the given key
		void insert_stack_object(intptr_t key);
		// Removes given key and adjust necessary indexes
		void remove_stack_object(intptr_t key);
		// Changes ownership of stack index
		void move_stack_object(intptr_t oldKey, intptr_t newKey);

		void push_stack_obj(intptr_t obj);

		template<LuaTypeOrValue T>
		void push_to_stack(const T& value);
		void push_value_to_stack(const LuaValue& value);

		void pop_from_stack(int32_t count);

		// Should only be used after catching an exception
		void clean_stack();

		template<LuaType T>
		[[nodiscard]] std::optional<T> get_from_stack(int32_t idx) noexcept;
		[[nodiscard]] LuaValue get_value_from_stack(int32_t idx) noexcept;

		// Returns nullptr if the type does not match, or idx is not a UserData
		template<typename T>
		T* get_userdata_from_stack(int32_t idx) noexcept;

		// All 3 assume the table is the previous item in the stack
		template<LuaTypeOrValue K, LuaType V>
		[[nodiscard]] std::optional<V> get_table_field(const K& key) noexcept;
		template<LuaTypeOrValue K>
		[[nodiscard]] LuaValue get_table_field_as_value(const K& key) noexcept;
		template<LuaTypeOrValue K, LuaTypeOrValue V>
		void set_table_field(const K& key, const V& value);

		void register_func(const std::string& name, lua_CFunction func) noexcept;

		template<typename T>
		void register_metatable(const LuaMetaTableData& table);

		template<LuaType type>
		[[nodiscard]] bool check_type(int32_t idx) const noexcept;

	private:
		// Overwriting the 'STACK_REGISTRY_KEY' in the stack will lead to eralier than expected destruction
		// Of the LuaStack object, the recomended way to use the registry is to create a table in the registry, 
		// Inside a field named after your program, and only use it, specially if unstrusted lua code may influence
		// The keys used
		static constexpr auto STACK_REGISTRY_KEY   = "LUA_STACK_REGISTRY_ENTRY";
		static constexpr auto STACK_METATABLE_NAME = "LUA_STACK_METATABLE";

		LuaStack(lua_State* state);

		// Throws if something is trying to access invalid stack positions
		// Should only happen if there's an error in LunarTelescope
		inline void check_idx(int32_t idx) const
		{
			if (idx > get_count_over_clean())
			{
				throw std::invalid_argument(std::format("{} is out of usable stack bounds", idx));
			}
		}

		lua_State* m_State = nullptr;

		// Number of valid StateRefs, Tables, etc...
		int32_t m_DependantObjectsCount = 0;

		// Used by living LuaTables, LuaFunctions, etc... to keep track of their lua objects on the stack
		std::unordered_map<intptr_t, int> m_DependObjStackPos;

		// Associates the index given by MetaIndex<T> with the name of the metatable
		std::unordered_map<uint32_t, std::string> m_Metatables;
	};

	bool value_is_list(const LuaValue& v);

	template<typename R, LuaTypeOrValue ...ARGS>
	LuaReturn<R> LuaStack::call_func(const std::string& name, const ARGS & ...args)
	{
		push_from_global(name);
		if (!check_type<LuaFunction>(-1))
		{
			pop_from_stack(1);
			return std::unexpected(std::format("{} is not a function", name));
		}
		
		return std::move(call_top_of_stack<R>(args...));
	}

	template<LuaTypeOrValue ...ARGS>
	LuaReturn<LuaNil> LuaStack::call_func_no_ret(const std::string& name, const ARGS&... args)
	{
		push_from_global(name);
		if (!check_type<LuaFunction>(-1))
		{
			pop_from_stack(1);
			return std::unexpected(std::format("{} is not a function", name));
		}

		call_top_of_stack_no_ret(args...);
		return LuaNil();
	}

	template<LuaType R, LuaTypeOrValue ...ARGS>
	LuaReturn<R> LuaStack::call_top_of_stack(const ARGS & ...args)
	{
		([&]
		{
			push_to_stack(args);
		} (), ...);

		if (lua_pcall(m_State, sizeof...(ARGS), 1, 0) != LUA_OK)
		{
			return std::unexpected(get_from_stack<std::string>(-1).value());
		}

		auto result = get_from_stack<R>(-1);
		pop_from_stack(1);

		if (!result)
		{
			return std::unexpected("Incorrect type for value");
		}

		return std::move(result.value());
	}

	template<LuaTypeOrValue ...ARGS>
	LuaReturn<LuaNil> LuaStack::call_top_of_stack_no_ret(const ARGS&... args)
	{
		([&]
		{
			push_to_stack(args);
		} (), ...);

		if (lua_pcall(m_State, sizeof...(ARGS), 0, 0) != LUA_OK)
		{
			return std::unexpected(get_from_stack<std::string>(-1).value());
		}

		return LuaNil();
	}

	template<LuaType T>
	void LuaStack::set_global(const std::string& name, const T& value)
	{
		push_to_stack(value);

		lua_setglobal(m_State, name.c_str());
	}

	template<LuaTypeOrValue T>
	void LuaStack::push_to_stack(const T& value)
	{
		if constexpr (std::is_same<T, LuaValue>::value)
		{
			push_value_to_stack(value);
		}
		else if constexpr (std::is_same<T, bool>::value)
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
		else if constexpr (std::is_same<T, LuaFunction>::value)
		{
			push_stack_obj(value.get_id());
		}
		else if constexpr (std::is_same<T, LuaUserData>::value)
		{
			push_stack_obj(value.get_id());
		}
		else
		{
			static_assert(false, "Invalid type to push_to_stack");
		}
	}

	template<LuaType T>
	std::optional<T> LuaStack::get_from_stack(int32_t idx) noexcept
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
		else if constexpr (std::is_same<T, LuaFunction>::value)
		{
			if (lua_isfunction(m_State, idx))
			{
				lua_pushvalue(m_State, idx);
				result.emplace(LuaFunction(this));
				pop_from_stack(1);
			}
		}
		else if constexpr (std::is_same<T, LuaUserData>::value)
		{
			if (lua_isuserdata(m_State, idx))
			{
				lua_pushvalue(m_State, idx);
				result.emplace(LuaUserData(this));
				pop_from_stack(1);
			}
		}
		else
		{
			static_assert(false, "Invalid type to get_from_stack");
		}

		return std::move(result);
	}

	template<LuaTypeOrValue K, LuaType V>
	std::optional<V> LuaStack::get_table_field(const K& key) noexcept
	{
		if constexpr (std::is_same<K, LuaValue>::value)
		{
			if (value_is_list(key))
			{
				return std::nullopt;
			}
		}

		if (!lua_istable(m_State, -1))
		{
			return std::nullopt;
		}
		push_to_stack(key);

		lua_gettable(m_State, -2);
		auto result = get_from_stack<V>(-1);
		// Pop value and leave table
		pop_from_stack(1);

		return std::move(result);
	}

	template<LuaTypeOrValue K, LuaTypeOrValue V>
	void LuaStack::set_table_field(const K& key, const V& value)
	{
		if constexpr (std::is_same<K, LuaValue>::value)
		{
			if (value_is_list(key))
			{
				return;
			}
		}
		if constexpr (std::is_same<V, LuaValue>::value)
		{
			if (value_is_list(value))
			{
				return;
			}
		}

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
		else if constexpr (std::is_same<type, LuaUserData>::value)
		{
			return lua_isuserdata(m_State, idx);
		}
		else
		{
			static_assert(false, "Invalid LuaType value");
		}
	}
}