#include "LuaStack.h"
#include "LuaObjects/LuaObjects.h"

extern "C" {
#include <lua.h>
#include <lauxlib.h>
}

#include <format>
#include <filesystem>
#include <unordered_map>
#include <stdexcept>

namespace LT {

	// Function to call the LuaStack destructor, to be called by Lua itself
	// Since calling the destructor before closing the lua_State will make LuaObjects use an invalid LuaStack*
	// And it cannot be called after closing the state since Lua will have freed the memory the LuaStack lived in
	static int destroy_stack(lua_State* state)
	{
		LuaStack* stack = LuaStack::get_stack(state);
		stack->~LuaStack();

		return 0;
	}

	LuaStack* LuaStack::create_stack_manager_for_state(lua_State* state)
	{
		// Make sure state doesn't already have a stack manager
		lua_pushstring(state, STACK_REGISTRY_KEY);
		lua_gettable(state, LUA_REGISTRYINDEX);
		
		bool hasStack = !(lua_isnil(state, -1));

		// Pop the result
		lua_pop(state, 1);

		if (hasStack)
		{
			throw std::logic_error("State alredy has a LuaStack");
		}

		lua_pushstring(state, STACK_REGISTRY_KEY);
		auto uData = reinterpret_cast<LuaStack*>(lua_newuserdata(state, sizeof(LuaStack)));
		// in-place constructor call
		new (uData) LuaStack(state);

		// Set metatable so that Lua itself calls the destructor for LuaStack
		luaL_newmetatable(state, STACK_METATABLE_NAME);

		lua_pushstring(state, "__index");
		lua_pushvalue(state, -2);
		lua_settable(state, -3);

		lua_pushstring(state, "__gc");
		lua_pushcfunction(state, destroy_stack);
		lua_settable(state, -3);

		lua_setmetatable(state, -2);

		lua_settable(state, LUA_REGISTRYINDEX);

		// Start lua stack with extra size
		lua_checkstack(state, LUA_MINSTACK * 2);

		return uData;
	}

	LuaStack* LuaStack::get_stack(lua_State* state)
	{
		lua_pushstring(state, STACK_REGISTRY_KEY);
		lua_gettable(state, LUA_REGISTRYINDEX);

		auto stack = reinterpret_cast<LuaStack*>(luaL_checkudata(state, -1, STACK_METATABLE_NAME));
		if (stack == nullptr)
		{
			throw std::runtime_error("State does not have a LuaStack");
		}

		// LuaL_checkudata doesn't push if it returns nullptr
		lua_pop(state, 1);

		return stack;
	}

	[[nodiscard]] LuaReturn<LuaValue> LuaStack::load_file(const std::filesystem::path& file)
	{
		if (luaL_loadfile(m_State, file.string().c_str()) != LUA_OK)
		{
			return std::unexpected(get_from_stack<std::string>(-1).value());
		}

		return std::move(call_top_of_stack_with_value({}));
	}

	[[nodiscard]] LuaReturn<LuaValue> LuaStack::do_string(const std::string& code)
	{
		if (luaL_loadstring(m_State, code.c_str()))
		{
			return std::unexpected(get_from_stack<std::string>(-1).value());
		}

		return std::move(call_top_of_stack_with_value({}));
	}

	LuaReturn<LuaValue> LuaStack::call_func_with_value(const std::string& name, std::initializer_list<LuaValue> args)
	{
		lua_getglobal(m_State, name.c_str());
		if (!check_type<LuaFunction>(-1))
		{
			pop_from_stack(1);
			return std::unexpected(std::format("{} is not a function", name));
		}

		return std::move(call_top_of_stack_with_value(std::move(args)));
	}

	LuaReturn<LuaValue> LuaStack::call_top_of_stack_with_value(std::initializer_list<LuaValue> args)
	{
		// Compares the before and after of the stack to count the number of values returned
		// -1 to account for the function alredy pushed into the stack
		int beforeCount = get_count_over_clean() - 1;

		for (auto& arg : args)
		{
			push_value_to_stack(arg);
		}

		if (lua_pcall(m_State, args.size(), LUA_MULTRET, 0) != LUA_OK)
		{
			return std::unexpected(get_from_stack<std::string>(-1).value());
		}

		uint32_t retCount = get_count_over_clean() - beforeCount;
		if (retCount == 0)
		{
			return LuaNil();
		}
		else if (retCount == 1)
		{
			LuaValue value = get_value_from_stack(-1);
			pop_from_stack(-1);
			return std::move(value);
		}
		
		LuaValueList retv;
		retv.reserve(retCount);

		for (int i = -retCount; i != 0; i++)
		{
			retv.emplace_back(get_value_from_stack(i));
		}
		pop_from_stack(retCount);

		return std::move(retv);
	}

	void LuaStack::push_from_global(const std::string& name)
	{
		lua_getglobal(m_State, name.c_str());
	}

	void LuaStack::push_registry_table()
	{
		lua_pushvalue(m_State, LUA_REGISTRYINDEX);
	}

	void LuaStack::push_new_table()
	{
		lua_newtable(m_State);
	}

	void LuaStack::push_function(lua_CFunction func)
	{
		lua_pushcfunction(m_State, func);
	}

	void LuaStack::push_new_userdata(size_t size)
	{
		lua_newuserdata(m_State, size);
	}

	void LuaStack::insert_stack_object(intptr_t key)
	{
		if (m_DependObjStackPos.contains(key))
		{
			throw std::logic_error("Stack object has alredy been registered");
		}

		// Put copy of top object into place
		lua_pushvalue(m_State, -1);
		lua_insert(m_State, -get_count_over_clean());

		for (auto& ite : m_DependObjStackPos)
		{
			ite.second -= 1;
		}
		m_DependObjStackPos.insert(std::pair(key, -1));

		m_DependantObjectsCount += 1;

		lua_checkstack(m_State, LUA_MINSTACK);
	}

	void LuaStack::remove_stack_object(intptr_t key)
	{
		auto ite = m_DependObjStackPos.find(key);
		if (ite == m_DependObjStackPos.end())
		{
			throw std::logic_error("Stack object has not been registered");
		}

		int idx = ite->second;
		m_DependObjStackPos.erase(key);

		for (auto& rest : m_DependObjStackPos)
		{
			if (rest.second < idx)
			{
				rest.second += 1;
			}
		}
		lua_remove(m_State, idx - get_count_over_clean());

		m_DependantObjectsCount -= 1;
	}

	void LuaStack::move_stack_object(intptr_t oldKey, intptr_t newKey)
	{
		auto ext = m_DependObjStackPos.extract(oldKey);
		ext.key() = newKey;
		m_DependObjStackPos.insert(std::move(ext));
	}

	void LuaStack::push_stack_obj(intptr_t obj)
	{
		auto ite = m_DependObjStackPos.find(obj);
		if (ite == m_DependObjStackPos.end())
		{
			throw std::logic_error("Stack object has not been registered");
		}
		
		lua_pushvalue(m_State, ite->second - get_count_over_clean());
	}

	void LuaStack::push_value_to_stack(const LuaValue& value)
	{
		LuaValueTypes type = value.get_type();
		switch (type)
		{
		case LT::LuaV_Nil:
			lua_pushnil(m_State);
			break;

		case LT::LuaV_Bool:
			lua_pushboolean(m_State, value.copy<bool>());
			break;
		case LT::LuaV_Int:
			lua_pushinteger(m_State, value.copy<lua_Integer>());
			break;
		case LT::LuaV_Float:
			lua_pushnumber(m_State, value.copy<lua_Number>());
			break;
		case LT::LuaV_String:
			lua_pushstring(m_State, value.copy<std::string>().c_str());
			break;
		case LT::LuaV_Table:
			value.copy<LuaTable>().push_to_stack();
			break;
		case LT::LuaV_Func:
			value.copy<LuaFunction>().push_to_stack();
			break;
		case LT::LuaV_UserData:
			value.copy<LuaUserData>().push_to_stack();
			break;
		case LT::LuaV_List:
			for (auto& v : value.copy<LuaValueList>())
			{
				push_value_to_stack(v);
			}
			break;

		default:
			// Should never happen
			throw std::runtime_error("LuaValue was in a invalid state");
			break;
		}
	}

	template<typename T>
	inline static T&& get_luaobj_from_stack(lua_State* state, LuaStack* stack, int32_t idx)
	{
		static_assert(std::derived_from<T, LuaObject>, "T is not a LuaObject");
		lua_pushvalue(state, idx);
		T obj = T(stack);
		stack->pop_from_stack(1);
		return std::move(obj);
	}

	LuaValue LuaStack::get_value_from_stack(int32_t idx) noexcept
	{
		check_idx(idx);

		auto type = lua_type(m_State, idx);
		switch (type)
		{
		case LUA_TNIL:
			return LuaNil();

		case LUA_TNUMBER:
			if (lua_isinteger(m_State, idx)) { return lua_tointeger(m_State, idx); }
			return lua_tonumber(m_State, idx);

		case LUA_TBOOLEAN:
			return static_cast<bool>(lua_toboolean(m_State, idx));

		case LUA_TSTRING:
			return std::string(lua_tostring(m_State, idx));

		case LUA_TTABLE:
			return get_luaobj_from_stack<LuaTable>(m_State, this, idx);

		case LUA_TFUNCTION:
			return get_luaobj_from_stack<LuaFunction>(m_State, this, idx);

		case LUA_TUSERDATA:
			return get_luaobj_from_stack<LuaUserData>(m_State, this, idx);

		case LUA_TTHREAD:
			[[fallthrough]];
		case LUA_TLIGHTUSERDATA:
			return LuaNil();

		default:
			break;
		}

		return LuaNil();
	}

	void LuaStack::pop_from_stack(int32_t count)
	{
		if (count < 0 || count > get_count_over_clean())
		{
			throw std::logic_error(std::format("{} is not a valid amount to pop from stack", count));
		}

		lua_pop(m_State, count);
	}

	void LuaStack::clean_stack()
	{
		lua_pop(m_State, get_count_over_clean());
	}

	void LuaStack::register_func(const std::string& name, lua_CFunction func) noexcept
	{
		lua_pushcfunction(m_State, func);
		lua_setglobal(m_State, name.c_str());
	}

	LuaStack::LuaStack(lua_State* state)
		: m_State(state)
	{
	}

	bool value_is_list(const LuaValue& v)
	{
		return v.is_type<LuaValueList>();
	}

}