#pragma once

#include <LuaStack.h>

#include <optional>
#include <variant>

namespace LT {

	// Matches the variant inside LuaValue
	enum LuaValueTypes : size_t
	{
		LuaV_Nil = 0,
		LuaV_Bool,
		LuaV_Int,
		LuaV_Float,
		LuaV_String,
		LuaV_Table,
		LuaV_Func,
		LuaV_UserData,
		LuaV_List,
	};

	class LuaValue
	{
	public:
		LuaValue() noexcept = default;
		~LuaValue() noexcept = default;

		LuaValue(const LuaValue& value) { m_Value = value.m_Value; }
		inline LuaValue& operator=(const LuaValue& value) { m_Value = value.m_Value; return *this; }

		LuaValue(LuaValue&& value) noexcept { m_Value = std::move(value.m_Value); value.m_Value = LuaNil(); }
		inline LuaValue& operator=(LuaValue&& value) noexcept { m_Value = std::move(value.m_Value); value.m_Value = LuaNil(); return *this; }

		template<LuaType T>
		LuaValue(const T& value) { m_Value = value; }
		template<LuaType T>
		inline LuaValue& operator=(const T& value) { m_Value = value; return *this; }

		template<LuaType T>
		[[nodiscard]] bool is_type() const noexcept;

		[[nodiscard]] inline LuaValueTypes get_type() const noexcept
		{
			return static_cast<LuaValueTypes>(m_Value.index());
		}

		// Returns a copy of the value
		// Throws if the type does not match or is nil
		template<LuaType T>
		[[nodiscard]] inline T copy() const;

		template<LuaType T>
		[[nodiscard]] inline std::optional<T> copy_or() const noexcept
		{
			try
			{
				std::optional<T> result = std::nullopt;
				result = copy<T>();
				return result;
			}
			catch (const std::exception&)
			{
				return std::nullopt;
			}
		}

		// Moves value from LuaValue
		// Throws on failure
		template<LuaType T>
		[[nodiscard]] inline T move_from()
		{
			if constexpr (std::is_same_v<T, LuaNil>)
			{
				throw std::logic_error("Attempt to move a nil value");
			}
			
			T value = std::get<T>(std::move(m_Value));
			m_Value = LuaNil();

			return std::move(value);
		}

	private:
		std::variant<
			LuaNil,
			bool,
			lua_Integer,
			lua_Number,
			std::string,
			LuaTable,
			LuaFunction,
			LuaUserData,
			LuaValueList
		> m_Value = LuaNil();
	};

	template<LuaTypeOrValue K>
	LuaValue LuaStack::get_table_field_as_value(const K& key) noexcept
	{
		if constexpr (std::is_same_v<K, LuaValue>)
		{
			if (value_is_list(key))
			{
				return LuaNil();
			}
		}

		if (!lua_istable(m_State, -1))
		{
			return LuaNil();
		}
		push_to_stack(key);

		lua_gettable(m_State, -2);
		LuaValue result = get_value_from_stack(-1);
		// Pop value and leave table
		pop_from_stack(1);

		return std::move(result);
	}

	template<LuaTypeOrValue K>
	LuaValue LuaTable::get_field_as_value(const K& key)
	{
		push_to_stack();
		LuaValue field = m_Stack->get_table_field_as_value(key);
		m_Stack->pop_from_stack(1);

		return std::move(field);
	}

	template<LuaType T>
	inline bool LuaValue::is_type() const noexcept
	{
		if constexpr (std::is_same_v<T, LuaNil>)
		{
			return std::holds_alternative<LuaNil>(m_Value);
		}
		else if constexpr (std::is_same_v<T, bool>)
		{
			return std::holds_alternative<bool>(m_Value);
		}
		else if constexpr (std::is_integral_v<T>)
		{
			return std::holds_alternative<lua_Integer>(m_Value);
		}
		else if constexpr (std::is_floating_point_v<T>)
		{
			return std::holds_alternative<lua_Number>(m_Value);
		}
		else if constexpr (std::is_same_v<T, std::string>)
		{
			return std::holds_alternative<std::string>(m_Value);
		}
		else if constexpr (std::is_same_v<T, LuaTable>)
		{
			return std::holds_alternative<LuaTable>(m_Value);
		}
		else if constexpr (std::is_same_v<T, LuaFunction>)
		{
			return std::holds_alternative<LuaFunction>(m_Value);
		}
		else if constexpr (std::is_same_v<T, LuaUserData>)
		{
			return std::holds_alternative<LuaUserData>(m_Value);
		}
		else if constexpr (std::is_same_v<T, LuaValueList>)
		{
			return std::holds_alternative<LuaValueList>(m_Value);
		}
		else
		{
			static_assert(false, "Inavlid type for LuaValue");
		}
	}

	template<LuaType T>
	inline T LuaValue::copy() const
	{
		if constexpr (std::is_same_v<T, LuaNil>)
		{
			throw std::logic_error("Attempt to copy nil LuaValue");
		}
		else if constexpr (std::is_same_v<T, bool>)
		{
			if (is_type<bool>())
			{
				return std::get<bool>(m_Value);
			}
		}
		else if constexpr (std::is_integral_v<T>)
		{
			if (is_type<lua_Integer>())
			{
				return static_cast<T>(std::get<lua_Integer>(m_Value));
			}
		}
		else if constexpr (std::is_floating_point_v<T>)
		{
			if (is_type<lua_Number>())
			{
				return static_cast<T>(std::get<lua_Number>(m_Value));
			}
		}
		else if constexpr (std::is_same_v<T, std::string>)
		{
			if (is_type<std::string>())
			{
				return std::get<std::string>(m_Value);
			}
		}
		else if constexpr (std::is_same_v<T, LuaTable>)
		{
			if (is_type<LuaTable>())
			{
				return std::get<LuaTable>(m_Value);
			}
		}
		else if constexpr (std::is_same_v<T, LuaFunction>)
		{
			if (is_type<LuaFunction>())
			{
				return std::get<LuaFunction>(m_Value);
			}
		}
		else if constexpr (std::is_same_v<T, LuaUserData>)
		{
			if (is_type<LuaUserData>())
			{
				return std::get<LuaUserData>(m_Value);
			}
		}
		else if constexpr (std::is_same_v<T, LuaValueList>)
		{
			if (is_type<LuaValueList>())
			{
				return std::get<LuaValueList>(m_Value);
			}
		}
		else
		{
			static_assert(false, "Invalid type for LuaValue");
		}

		throw std::logic_error("Attemp to retrieve wrong type from LuaValue");
	}

}