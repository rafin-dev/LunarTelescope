module;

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

export module LunarTelescope:LuaStack;

namespace LT {

	export enum LuaType
	{
		LuaTypeNil = 0,
		LuaTypeBoolean,
		LuaTypeInteger,
		LuaTypeNumber,
		LuaTypeString,
		LuaTypeTable,
		LuaTypeUserData,
		LuaTypeFunction
	};

	class LuaTable;
	class LuaState;

	class LuaStack
	{
	public:
		~LuaStack() = default;

		static LuaStack* create_stack_manager_for_state(lua_State* state);
		static LuaStack* get_stack(lua_State* state);

		bool can_safely_close() const { return m_DependantObjectsCount == 0; }

		void new_state_ref() { m_DependantObjectsCount += 1; }
		void delete_state_ref() { m_DependantObjectsCount -= 1; }

		void load_file(const std::filesystem::path& file);
		void do_string(const std::string& code);

		template<typename R, typename... ARGS>
		std::optional<R> call_func(const std::string& name, const ARGS&... args);
		template<std::void_t, typename... ARGS>
		void call_func(const std::string& name, const ARGS&... args);

		void push_from_global(const std::string& name);
		
		template<typename T>
		void set_global(const std::string& name, const T& value);

		LuaTable new_table();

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
		std::optional<T> get_from_stack(int32_t idx) const;

		template<auto func, typename RETURN, typename... ARGS>
		void register_func(const std::string& name, RETURN(func_arg)(ARGS...));

		template<LuaType type>
		bool check_type(int32_t idx) const { static_assert(false, "Invalid LuaType"); }
		template<>
		bool check_type<LuaTypeNil>(int32_t idx) const { check_idx(idx); return lua_isnil(m_State, idx); }
		template<>
		bool check_type<LuaTypeBoolean>(int32_t idx) const { check_idx(idx); return lua_isboolean(m_State, idx); }
		template<>
		bool check_type<LuaTypeInteger>(int32_t idx) const { check_idx(idx); return lua_isinteger(m_State, idx); }
		template<>
		bool check_type<LuaTypeNumber>(int32_t idx) const { check_idx(idx); return lua_isnumber(m_State, idx); }
		template<>
		bool check_type<LuaTypeString>(int32_t idx) const { check_idx(idx); return lua_isstring(m_State, idx); }
		template<>
		bool check_type<LuaTypeTable>(int32_t idx) const { check_idx(idx); return lua_istable(m_State, idx); }
		template<>
		bool check_type<LuaTypeUserData>(int32_t idx) const { check_idx(idx); return lua_isuserdata(m_State, idx); }
		template<>
		bool check_type<LuaTypeFunction>(int32_t idx) const { check_idx(idx); return lua_isfunction(m_State, idx); }

	private:
		static constexpr const char* STACK_REGISTRY_KEY = "LUA_STACK_REGISTRY_ENTRY";
		static constexpr const char* STACK_METATABLE_NAME = "LUA_STACK_METATABLE";

		LuaStack(lua_State* state);

		inline int get_count_over_clean() const { return lua_gettop(m_State) - m_DependObjStackPos.size(); }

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

	template<typename R, typename ...ARGS>
	std::optional<R> LuaStack::call_func(const std::string& name, const ARGS & ...args)
	{
		push_from_global(name);
		if (!check_type<LuaTypeFunction>(-1))
		{
			pop_from_stack(1);
			throw std::logic_error(std::format("{} is not a function", name));
		}

		([&]
		{
			push_to_stack(args);
		} (), ...);

		if (lua_pcall(m_State, sizeof...(ARGS), 1, 0) != LUA_OK)
		{
			throw std::runtime_error(*get_from_stack<std::string>(-1));
		}

		auto result = get_from_stack<R>(-1);
		pop_from_stack(1);

		return result;
	}

	template<std::void_t, typename ...ARGS>
	void LuaStack::call_func(const std::string& name, const ARGS & ...args)
	{
		push_from_global(name);
		if (!check_type<LuaTypeFunction>(-1))
		{
			pop_from_stack(1);
			throw std::logic_error(std::format("{} is not a function", name));
		}

		([&]
		{
			push_to_stack(args);
		} (), ...);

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
			lua_pushstring(m_State, value);
		}
		else if constexpr (std::is_same<T, const char*>::value)
		{
			lua_pushstring(m_State, value);
		}
		else if constexpr (std::is_same<T, LuaTable>::value)
		{
			push_stack_obj(value, value.get_id());
		}
		else
		{
			static_assert(false, "Invalid type to push_to_stack");
		}
	}

	template<typename T>
	std::optional<T> LuaStack::get_from_stack(int32_t idx) const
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
				result = lua_tointeger(m_State, idx);
			}
		}
		else if constexpr (std::is_floating_point<T>::value)
		{
			if (lua_isnumber(m_State, idx))
			{
				result = lua_tonumber(m_State, idx);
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
				result.emplace(LuaTable(m_State));
			}
		}
		else
		{
			static_assert(false, "Invalid type to get_from_stack");
		}

		return result;
	}

	template<int count, typename T>
	static void set_arg(LuaStack& stack, LuaState* state, T& t, int idx)
	{
		t = stack.get_from_stack(idx);
	}
	template<int count, LuaState*>
	static void set_arg(LuaStack& stack, LuaState* state, LuaState*& t, int idx)
	{
		if (idx != count)
		{
			throw std::logic_error("LuaState* can only be the last parameter");
		}

		t = state;
	}

	template<auto func, typename RETURN, typename ...ARGS>
	void LuaStack::register_func(const std::string& name, RETURN(func_arg)(ARGS...))
	{
		auto caller = [](lua_State* l)
		{
			auto lunarState = LuaState(l);
			auto* stack = LuaStack::get_stack(l);
			std::tuple<ARGS...> args;

			std::apply([&](auto&&... t) { int i = 0; ((set_arg<sizeof...(ARGS)>(*this, &lunarState, t, i -= 1)), ...); }, args);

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
		};

		lua_pushcfunction(m_State, caller);
		lua_setglobal(m_State, name.c_str());
	}

}