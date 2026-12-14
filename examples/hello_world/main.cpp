#include <functional>
#include <string>
#include <iostream>

import LunarTelescope;

int testing(std::string str)
{
	std::cout << str << std::endl;
	return 52;
}

int main()
{
	LT::LuaState state;
	state.register_func<testing>("testing");
	state.load_file("helloWorld.lua");
}