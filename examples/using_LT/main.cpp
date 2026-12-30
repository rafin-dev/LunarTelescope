#include <LunarTelescope.h>

#include <iostream>

void greet(std::string name, int age);

int main()
{
	LT::LuaState state;
	state.register_func<greet>("greet");

	std::ignore = state.load_file("UsingLT.lua");

	std::cout << "Starting C++ Section" << std::endl;

	// These assume the LuaReturn has a value
	std::string name = state.call_func<std::string>("get_name").value(); // Call lua function and retrieve result
	int age = state.get_global_variable<int>("age").value(); // Get lua global variable

	greet(name, age);
	std::cout << "Ended C++ Section" << std::endl;
}

void greet(std::string name, int age)
{
	std::cout << std::endl;
	std::cout << "Hello, " << name << " you are " << age << " years old!" << std::endl;
	std::cout << std::endl;
}
