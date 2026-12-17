#include <functional>
#include <string>
#include <iostream>

import LunarTelescope;

std::string testing(std::string str, int a, float b)
{
	std::cout << str << a << b << std::endl;
	return "Testing complete";
}

void testing2(LT::LuaState* state)
{
	state->call_func_no_ret("lua_fun", 999);
}

int main()
{
	try 
	{
		LT::LuaState state;
		state.register_func<testing>("testing");
		state.register_func<testing2>("test2");
		state.load_file("helloWorld.lua");
		{
			auto table = state.get_global_variable<LT::LuaTable>("hello");
			std::cout << *table->get_field<const char*, int>("hi") << std::endl;

			auto localTable = state.call_func<LT::LuaTable>("ret_table");
			std::cout << *localTable->get_field<const char*, std::string>("test") << std::endl;
			localTable->set_field<const char*, const char*>("test", "Goodbye world!");
			std::cout << *localTable->get_field<const char*, std::string>("test") << std::endl;

			state.call_func_no_ret("use_table", *table, *localTable);
		}
		std::cout << *state.call_func<int>("lua_fun", 10) << std::endl;
		state.close_state();
	}
	catch (std::exception& e)
	{
		std::cerr << e.what() << std::endl;
		throw;
	}
}