#pragma once

#include "LuaStack.h"

extern "C" {
#include <lua.h>
}

#include <optional>
#include <variant>
#include <format>
#include <iostream>

namespace LT {

	// All LuaObject classes are cleared here to avoid problems with circular dependencie with LuaValue

	class LuaValue;

	// Represents a reference to a lua object (table, func, etc...) that lives on the stack
	class LuaObject
	{
	public:
		virtual ~LuaObject() noexcept
		{
			if (m_Stack == nullptr)
			{
				return;
			}

			try
			{
				m_Stack->remove_stack_object(get_id());
			}
			catch (const std::exception& e)
			{
				std::cerr << e.what() << std::endl;
			}
			m_Stack = nullptr;
		}

		// LuaStack keeps track of which C++ objects owns what reference with ptrs as identifiers
		[[nodiscard]] inline std::intptr_t get_id() const noexcept { return std::intptr_t(this); }

		[[nodiscard]] inline bool is_valid() const noexcept { return m_Stack != nullptr; }

	protected:
		LuaStack* m_Stack = nullptr;

		inline void push_to_stack() const { m_Stack->push_stack_obj(get_id()); }
	};

	class LuaTable : public LuaObject
	{
	public:
		LuaTable() = default;
		LuaTable(const LuaTable& table) noexcept;
		LuaTable& operator=(const LuaTable& table) noexcept;
		~LuaTable() noexcept override = default;

		LuaTable(LuaTable&& table) noexcept;
		LuaTable& operator=(LuaTable&& table) noexcept;

		template<LuaTypeOrValue K, LuaType V>
		[[nodiscard]] std::optional<V> get_field(const K& key);

		template<LuaTypeOrValue K>
		[[nodiscard]] LuaValue get_field_as_value(const K& key);

		template<LuaTypeOrValue K, LuaTypeOrValue V>
		void set_field(const K& key, const V& value);

	private:
		LuaTable(LuaStack* stack);

		friend class LuaState;
		friend class LuaStack;
	};

	class LuaFunction : public LuaObject
	{
	public:
		LuaFunction() = default;
		LuaFunction(const LuaFunction& func) noexcept;
		LuaFunction& operator=(const LuaFunction& func) noexcept;
		~LuaFunction() noexcept override = default;

		LuaFunction(LuaFunction&& func) noexcept;
		LuaFunction& operator=(LuaFunction&& func) noexcept;

		template<typename R, typename... ARGS>
		[[nodiscard]] std::optional<R> call(const ARGS&... args) const;

		template<typename... ARGS>
		void call_no_ret(const ARGS&... args);

		LuaValue call_with_value(std::initializer_list<LuaValue> args = {});

		[[nodiscard]] LuaValue operator()(std::initializer_list<LuaValue> args = {}) const;

	private:
		LuaFunction(LuaStack* stack);

		friend class LuaState;
		friend class LuaStack;
	};

	class LuaUserData : public LuaObject
	{
	public:
		LuaUserData() = default;
		LuaUserData(const LuaUserData& data) noexcept;
		LuaUserData& operator=(const LuaUserData& data) noexcept;
		~LuaUserData() noexcept override = default;

		LuaUserData(LuaUserData&& data) noexcept;
		LuaUserData& operator=(LuaUserData&& func) noexcept;

		template<typename T>
		T* get()
		{
			T* value = nullptr;
			push_to_stack();

			value = m_Stack->get_userdata_from_stack<T>(-1);

			m_Stack->pop_from_stack(1);
			return value;
		}

	private:
		LuaUserData(LuaStack* stack);

		friend class LuaState;
		friend class LuaStack;
	};

	struct LuaMetaTableData
	{
		LuaMetaTableData(const std::string& name, LuaFunction constructor, LuaFunction destructor,
			std::unordered_map<std::string, LuaFunction> methods = {}) noexcept
			: Name(name), Constructor(std::move(constructor)), Destructor(std::move(destructor)), Methods(std::move(methods))
		{
		}
		~LuaMetaTableData() noexcept = default;

		std::string Name;
		LuaFunction Constructor;
		LuaFunction Destructor;
		std::unordered_map<std::string, LuaFunction> Methods;
	};

	// Create unique ids for each T in runtime
	struct MetaIndexBase
	{
	protected:
		static uint32_t s_CurrentIndex;
	};
	template<typename T>
	struct MetaIndex : private MetaIndexBase
	{
		inline static uint32_t TypeMetaIndex = MetaIndexBase::s_CurrentIndex++;
	};
	constexpr const char* MetaIndexStr = "__LtMetaIndex";


	// This method need to be defined here to avoid circular dependencies problems
	template<typename T>
	void LuaStack::register_metatable(const LuaMetaTableData& table)
	{
		// TODO: add compile option to disable checks
		if (!table.Constructor.is_valid())
		{
			throw std::logic_error(std::format("Invalid constructor for metatable {}", table.Name));
		}
		if (!table.Destructor.is_valid())
		{
			throw std::logic_error(std::format("Invalid destructor for metatable {}", table.Name));
		}
		for (auto& ite : table.Methods)
		{
			if (!ite.second.is_valid())
			{
				throw std::logic_error(std::format("Invalid method {} for metatable {}", ite.first, table.Name));
			}
		}

		m_Metatables.insert({ MetaIndex<T>::TypeMetaIndex, table.Name });
		luaL_newmetatable(m_State, table.Name.c_str());

		// metatable.__index = metatable
		lua_pushstring(m_State, "__index");
		lua_pushvalue(m_State, -2);
		lua_settable(m_State, -3);

		// metatable.__LtMetaIndex = MetaIndex<T>::TypeMetaIndex
		lua_pushstring(m_State, MetaIndexStr);
		lua_pushinteger(m_State, MetaIndex<T>::TypeMetaIndex);
		lua_settable(m_State, -3);

		// metatable.new = constructor
		lua_pushstring(m_State, "new");
		table.Constructor.push_to_stack();
		lua_settable(m_State, -3);

		// metatable.__gc = constructor
		// Is called when the garbage collector collects the user data
		lua_pushstring(m_State, "__gc");
		table.Destructor.push_to_stack();
		lua_settable(m_State, -3);

		for (auto& ite : table.Methods)
		{
			lua_pushstring(m_State, ite.first.c_str());
			ite.second.push_to_stack();
			lua_settable(m_State, -3);
		}

		lua_setglobal(m_State, table.Name.c_str());
	}

	template<typename T>
	void LuaStack::set_userdata_metatable(int32_t idx)
	{
		if (!check_type<LuaUserData>(idx))
		{
			throw std::logic_error("Value is not userdata");
		}

		auto ite = m_Metatables.find(MetaIndex<T>::TypeMetaIndex);
		if (ite == m_Metatables.end())
		{
			throw std::logic_error("Metatable does not exist");
		}

		luaL_getmetatable(m_State, ite->second.c_str());
		lua_setmetatable(m_State, idx - 1);
	}


	template<typename T>
	T* LuaStack::get_userdata_from_stack(int32_t idx)
	{
		if (!check_type<LuaUserData>(idx))
		{
			return nullptr;
		}

		lua_getmetatable(m_State, idx);
		lua_pushstring(m_State, MetaIndexStr);
		lua_gettable(m_State, -2);

		int32_t metaIndex = *get_from_stack<int32_t>(idx);
		pop_from_stack(2); 

		if (metaIndex == MetaIndex<T>::TypeMetaIndex)
		{
			return reinterpret_cast<T*>(lua_touserdata(m_State, idx));
		}

		return nullptr;
	}

	template<LuaTypeOrValue K, LuaType V>
	std::optional<V> LuaTable::get_field(const K& key)
	{
		push_to_stack();
		auto field = m_Stack->get_table_field<K, V>(key);
		m_Stack->pop_from_stack(1);
		return std::move(field);
	}

	template<LuaTypeOrValue K>
	LuaValue LuaTable::get_field_as_value(const K& key)
	{
		push_to_stack();
		LuaValue field = m_Stack->get_table_field_as_value(key);
		m_Stack->pop_from_stack(1);

		return std::move(field);
	}

	template<LuaTypeOrValue K, LuaTypeOrValue V>
	void LuaTable::set_field(const K& key, const V& value)
	{
		push_to_stack();
		m_Stack->set_table_field(key, value);
		m_Stack->pop_from_stack(1);
	}

	template<typename R, typename ...ARGS>
	std::optional<R> LuaFunction::call(const ARGS & ...args) const
	{
		push_to_stack();
		return std::move(m_Stack->call_func(args...));
	}

	template<typename ...ARGS>
	void LuaFunction::call_no_ret(const ARGS & ...args)
	{
		push_to_stack();
		m_Stack->call_func_no_ret(args...);
	}
}

#include <LuaValue.h>