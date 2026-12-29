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

		[[nodiscard]] inline std::intptr_t get_id() const noexcept { return std::intptr_t(this); }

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

	private:
		LuaUserData(LuaStack* stack);

		friend class LuaState;
		friend class LuaStack;
	};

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