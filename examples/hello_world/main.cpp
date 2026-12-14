#include <functional>
#include <string>
#include <iostream>

import LunarTelescope;

std::string testing(std::string str)
{
	std::cout << str << std::endl;
	return "Testing complete";
}

int main()
{
	LT::LuaState state;
	state.register_func<testing>("testing");
	state.load_file("helloWorld.lua");
	int i = state.call_func<int>("lua_fun", 10);
	std::cout << i << std::endl;
}