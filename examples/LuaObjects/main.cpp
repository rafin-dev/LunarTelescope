#include <LunarTelescope.h>

#include <iostream>

int main()
{
	LT::LuaState state;
	std::ignore = state.load_file("luaObjects.lua");

	// Get function as LuaObject
	auto func = state.get_global_variable<LT::LuaFunction>("LuaFunction").value();
	std::ignore = func({ std::string("Rafael") }); // Call func

	auto gTable = state.get_global_variable<LT::LuaTable>("GlobalTable").value();
	// Get field as value takes the Key type as an argument parameter
	std::ignore = func({ gTable.get_field_as_value<std::string>("name") });

	auto returnedTable = state.call_func<LT::LuaTable>("ReturnsTable").value();
	std::cout << returnedTable.get_field<std::string, std::string>("hi").value() << std::endl;

	auto createdTable = state.new_table();
	createdTable.set_field<std::string, std::string>("name", "No name");
	createdTable.set_field<int, std::string>(1, "No name 2");
	
	std::ignore = func({ createdTable.get_field_as_value<std::string>("name") });
	std::ignore = func({ createdTable.get_field_as_value<int>(1) });

	// The registry is used as a LuaTable Object
	LT::LuaTable regsitry = state.get_registry();
}