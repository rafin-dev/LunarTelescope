#pragma once

#include <LuaStack.h>

#include <optional>
#include <variant>

namespace LT {

	class LuaTable;
	class LuaFunction;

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
		inline LuaValue& operator=(LuaValue&& value) { m_Value = std::move(value.m_Value); value.m_Value = LuaNil(); return *this; }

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
			if constexpr (std::is_same<T, LuaNil>::value)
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
			LuaValueList
		> m_Value = LuaNil();
	};

	template<LuaType T>
	inline bool LuaValue::is_type() const noexcept
	{
		if constexpr (std::is_same<T, LuaNil>::value)
		{
			return std::holds_alternative<LuaNil>(m_Value);
		}
		else if constexpr (std::is_same<T, bool>::value)
		{
			return std::holds_alternative<bool>(m_Value);
		}
		else if constexpr (std::is_integral<T>::value)
		{
			return std::holds_alternative<lua_Integer>(m_Value);
		}
		else if constexpr (std::is_floating_point<T>::value)
		{
			return std::holds_alternative<lua_Number>(m_Value);
		}
		else if constexpr (std::is_same<T, std::string>::value)
		{
			return std::holds_alternative<std::string>(m_Value);
		}
		else if constexpr (std::is_same<T, LuaTable>::value)
		{
			return std::holds_alternative<LuaTable>(m_Value);
		}
		else if constexpr (std::is_same<T, LuaFunction>::value)
		{
			return std::holds_alternative<LuaFunction>(m_Value);
		}
		else if constexpr (std::is_same<T, LuaValueList>::value)
		{
			return std::holds_alternative<LuaValueList>(m_Value);
		}
		else
		{
			static_assert(false, "Inavlid type for LuaValue");
		}

		return false;
	}

	template<LuaType T>
	inline T LuaValue::copy() const
	{
		if constexpr (std::is_same<T, LuaNil>::value)
		{
			throw std::logic_error("Attempt to copy nil LuaValue");
		}
		else if constexpr (std::is_same<T, bool>::value)
		{
			if (is_type<bool>())
			{
				return std::get<bool>(m_Value);
			}
		}
		else if constexpr (std::is_integral<T>::value)
		{
			if (is_type<lua_Integer>())
			{
				return static_cast<T>(std::get<lua_Integer>(m_Value));
			}
		}
		else if constexpr (std::is_floating_point<T>::value)
		{
			if (is_type<lua_Number>())
			{
				return static_cast<T>(std::get<lua_Number>(m_Value));
			}
		}
		else if constexpr (std::is_same<T, std::string>::value)
		{
			if (is_type<std::string>())
			{
				return std::get<std::string>(m_Value);
			}
		}
		else if constexpr (std::is_same<T, LuaTable>::value)
		{
			if (is_type<LuaTable>())
			{
				return std::get<LuaTable>(m_Value);
			}
		}
		else if constexpr (std::is_same<T, LuaValueList>::value)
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