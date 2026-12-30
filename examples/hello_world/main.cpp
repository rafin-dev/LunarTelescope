#include <LunarTelescope.h>

#include <iostream>

int main()
{
	LT::LuaState state;
	try
	{
		std::ignore = state.load_file("HelloWorld.lua");
		state.do_string("print('Hello World from String')");
	}
	catch (std::exception e)
	{
		std::cerr << e.what() << std::endl;
		throw;
	}
}