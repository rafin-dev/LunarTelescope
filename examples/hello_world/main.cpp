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
	state->call_func("lua_fun", 999);
}

int main()
{
	try 
	{
		LT::LuaState state;
		state.register_func<testing>("testing");
		state.register_func<testing2>("test2");
		state.load_file("helloWorld.lua");
		std::cout << state.call_func<int>("lua_fun", 10) << std::endl;
	}
	catch (std::exception& e)
	{
		std::cerr << e.what() << std::endl;
		throw;
	}
}