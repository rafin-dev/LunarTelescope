#include <LunarTelescope.h>

#include <iostream>

int main()
{
	LT::LuaState state;
	std::ignore = state.load_file("HelloWorld.lua");
	std::ignore = state.do_string("print('Hello World from String')");
}