#pragma once

#include <cstdint>

namespace LT {

	class LuaObject
	{
	public:
		virtual ~LuaObject() = default;

		inline [[nodiscard]] std::intptr_t get_id() const noexcept { return std::intptr_t(this); }
	};

}