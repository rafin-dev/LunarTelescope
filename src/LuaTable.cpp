module;

extern "C" {
#include <lua.h>
#include <lauxlib.h>
}

#include <format>
#include <optional>
#include <string>
#include <stdexcept>
#include <iostream>

module LunarTelescope;

import :LuaStateData;

namespace LT {

	LuaTable::LuaTable(const LuaTable& table)
	{
		m_State = table.m_State;
		m_StateData = table.m_StateData;
		m_Identifier = table.m_Identifier;

		m_StateData->DependantObjectsCount += 1;

		if (!m_Identifier.has_value())
		{
			lua_pushvalue(m_State, table.get_stack_table_index());

			for (auto& ite : m_StateData->StackTablePositions)
			{
				ite.second -= 1;
			}
			m_StateData->StackTablePositions.insert(std::pair(reinterpret_cast<std::intptr_t>(this), -1));
		}
	}

	LuaTable::~LuaTable()
	{
		if (m_State == nullptr)
		{
			return;
		}

		m_StateData->DependantObjectsCount -= 1;

		if (!is_global())
		{
			auto currentIte = m_StateData->StackTablePositions.find(get_stack_map_key());
			auto idx = currentIte->second;
			m_StateData->StackTablePositions.erase(currentIte);

			lua_remove(m_State, idx - (m_StateData->StackTablePositions.size() - lua_gettop(m_State)));

			// Adjust remaining indexes due to removal
			for (auto& ite : m_StateData->StackTablePositions)
			{
				if (ite.second < idx)
				{
					ite.second += 1;
				}
			}
		}
	}

	LuaTable::LuaTable(LuaTable&& table)
	{
		m_State = table.m_State;
		m_StateData = table.m_StateData;
		m_Identifier = std::move(table.m_Identifier);

		if (!table.is_global())
		{
			auto ext = m_StateData->StackTablePositions.extract(table.get_stack_map_key());
			ext.key() = get_stack_map_key();
			m_StateData->StackTablePositions.insert(std::move(ext));
		}

		table.m_State = nullptr;
		table.m_StateData = nullptr;
		table.m_Identifier.reset();
	}

	LuaTable& LuaTable::operator=(LuaTable&& table)
	{
		*this = std::move(table);
		return *this;
	}

	LuaTable::LuaTable(lua_State* state, const std::string& name)
	{
		m_State = state;

		m_StateData = LuaStateData::get_state_data(m_State);
		m_StateData->DependantObjectsCount += 1;

		lua_getglobal(m_State, name.c_str());
		if (!lua_istable(m_State, -1))
		{
			lua_pop(m_State, 1);
			throw std::logic_error(std::format("Global {} is not a table", name));
		}
		lua_pop(m_State, 1);

		m_Identifier = name;
	}

	LuaTable::LuaTable(lua_State* state)
	{
		m_State = state;

		m_StateData = LuaStateData::get_state_data(m_State);
		m_StateData->DependantObjectsCount += 1;

		if (!lua_istable(m_State, -1))
		{
			throw std::logic_error("Top of the stack is not a table");
		}

		for (auto& ite : m_StateData->StackTablePositions)
		{
			ite.second -= 1;
		}
		m_StateData->StackTablePositions.insert(std::pair(get_stack_map_key(), -1));
	}

	int LuaTable::get_stack_table_index() const
	{
		return m_StateData->StackTablePositions.at(get_stack_map_key());
	}

	std::intptr_t LuaTable::get_stack_map_key() const
	{
		return std::intptr_t(this);
	}

	void LuaTable::push_to_stack()
	{
		if (m_Identifier.has_value())
		{
			lua_getglobal(m_State, m_Identifier->c_str());
		}
		else
		{
			lua_pushvalue(m_State, get_stack_table_index());
		}

		if (!lua_istable(m_State, -1))
		{
			throw std::runtime_error("Table is no longer table");
		}
	}

}